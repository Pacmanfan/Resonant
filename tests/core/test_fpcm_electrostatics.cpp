// The electrical control field (Prompt 36, REQ-CHAT-20261128-155, RES-FPCM-010..012): the potential
// and the field of a programmable region solved from its electrodes - uniform V / t only where the
// electrodes make it so, decaying beyond a segmented electrode, linear in the channel voltages,
// with the channels' supplied energy equal to the body's stored energy.
#include "coupling/FpcmElectrostatics.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {

fpcm::Workspace strip(bool segmented)
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.induced-strain";
    m.state = {{"electricField", "Electric field across the layer", "V/m", materialstate::VariableClass::Reversible, ""}};
    m.controls = {{"voltage", "electric-potential", "V", ""}};
    fpcm::Limit v;
    v.quantity = "electric-potential";
    v.unit = "V";
    v.validatedMin = -100.0;
    v.validatedMax = 150.0;
    v.documentedMin = -150.0;
    v.documentedMax = 250.0;
    v.hardMin = -200.0;
    v.hardMax = 400.0;
    v.source = "illustrative";
    fpcm::Limit f;
    f.quantity = "electric-field";
    f.unit = "V/m";
    f.validatedMax = 4e5;
    f.documentedMax = 8e5;
    f.hardMax = 2e6;
    f.source = "illustrative";
    m.envelope.limits = {v, f};
    fpcm::Workspace w;
    w.materials = {m};
    w.channels = {{"a", "voltage", -100.0, 150.0, std::nullopt, ""}, {"b", "voltage", -100.0, 150.0, std::nullopt, ""}};
    fpcm::ProgrammableRegion r;
    r.id = "strip";
    r.material = "pzt5a";
    r.length = 0.04;
    r.width = 0.01;
    r.thickness = 0.5e-3;
    r.cellsX = 4;
    r.cellsY = 1;
    r.electrodes.push_back({"ground", "strip", "bottom", 0.0, 0.0, 0.04, 0.01, "ground"});
    if (segmented) {
        r.electrodes.push_back({"top-a", "strip", "top", 0.0, 0.0, 0.01, 0.01, "a"});
        r.electrodes.push_back({"top-b", "strip", "top", 0.03, 0.0, 0.04, 0.01, "b"});
    } else {
        r.electrodes.push_back({"top", "strip", "top", 0.0, 0.0, 0.04, 0.01, "a"});
    }
    w.regions = {r};
    return w;
}

}  // namespace

TEST(FpcmElectrostatics, FullElectrodesGiveTheUniformFieldAndTheEnergyCloses)
{
    const fpcm::Workspace w = strip(false);
    ASSERT_TRUE(w.validate().ok()) << w.validate().message();
    auto f = solveControlField(w, "strip", {{"a", 100.0}});
    ASSERT_TRUE(f.ok()) << f.message();
    const double E = -100.0 / 0.5e-3;  // top at +100 V over the grounded bottom: the field points inwards
    for (const auto& c : f.value().cells) {
        EXPECT_NEAR(c.meanField / E, 1.0, 0.02) << c.ix;
        EXPECT_DOUBLE_EQ(c.reducedOrderField, E);
        EXPECT_GT(c.elements, 0);
    }
    // 1/2 sum V Q, charging from zero, is the stored elastic and dielectric energy.
    EXPECT_GT(f.value().storedEnergy, 0.0);
    EXPECT_NEAR(f.value().suppliedEnergy / f.value().storedEnergy, 1.0, 1e-6);
    EXPECT_EQ(f.value().channelEnvelope.at("a"), "within the validated operating range");
    EXPECT_NE(f.value().fidelity.find("solved"), std::string::npos);
    // The solved field as the region's actual state, bound to the material's revision.
    auto snap = fieldSnapshot(w, f.value(), "field-1");
    ASSERT_TRUE(snap.ok()) << snap.message();
    fpcm::Workspace kept = w;
    kept.history.push_back(snap.value());
    EXPECT_TRUE(kept.validate().ok()) << kept.validate().message();
    EXPECT_TRUE(kept.staleSnapshots().empty());
    EXPECT_EQ(snap.value().kind, "actual");
}

TEST(FpcmElectrostatics, ASegmentedElectrodeConcentratesTheFieldAndItDecaysBeyond)
{
    const fpcm::Workspace w = strip(true);
    ASSERT_TRUE(w.validate().ok()) << w.validate().message();
    auto a = solveControlField(w, "strip", {{"a", 100.0}});
    ASSERT_TRUE(a.ok()) << a.message();
    const double E = 100.0 / 0.5e-3;
    // Under the driven electrode the field is the reduced-order one; under the bare top face it
    // decays (the bare face is not an equipotential: no field is assumed there).
    EXPECT_NEAR(a.value().cell(0, 0)->meanField / -E, 1.0, 0.05);
    EXPECT_LT(std::abs(a.value().cell(2, 0)->meanField), 0.05 * E);
    EXPECT_EQ(a.value().cell(2, 0)->reducedOrderField, 0.0);
    // The edge of the electrode concentrates the field beyond the uniform value somewhere.
    EXPECT_GT(a.value().maxField, 0.99 * E);
    // Linear: two channels superpose.
    auto b = solveControlField(w, "strip", {{"b", -50.0}});
    auto both = solveControlField(w, "strip", {{"a", 100.0}, {"b", -50.0}});
    ASSERT_TRUE(b.ok() && both.ok());
    for (int ix = 0; ix < 4; ++ix)
        EXPECT_NEAR(both.value().cell(ix, 0)->meanField, a.value().cell(ix, 0)->meanField + b.value().cell(ix, 0)->meanField, 1e-6 * E) << ix;
    EXPECT_NEAR(both.value().suppliedEnergy / both.value().storedEnergy, 1.0, 1e-6);
    // Beyond the validated range the channel and the field are flagged; an unknown channel is refused.
    auto high = solveControlField(w, "strip", {{"a", 300.0}});
    ASSERT_TRUE(high.ok());
    EXPECT_EQ(high.value().channelEnvelope.at("a"), "outside the known operating limits");
    EXPECT_FALSE(high.value().warnings.empty());
    EXPECT_FALSE(solveControlField(w, "strip", {{"c", 1.0}}).ok());
}
