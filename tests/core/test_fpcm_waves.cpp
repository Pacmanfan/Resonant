// Programmable elastic waves (Prompt 36, REQ-CHAT-20261128-158, RES-FPCM-020..023): the flexural
// field of a plate carrying shunted piezoelectric patches, its resolution and power balance, the
// laminate's shunt-dependent stiffness and damping, a resistive band suppressing what passes it, and
// a second configuration bending the wave - every field solved, none assigned.
#include "coupling/FpcmWaves.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kFrequency = 5000.0;

fpcm::Workspace patches()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a-patch";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.shunt-stiffness";
    m.controls = {{"shunt", "shunt-impedance", "-", "the circuit across each patch's electrodes"}};
    fpcm::Workspace w;
    w.materials = {m};
    fpcm::ProgrammableRegion r;
    r.id = "lens";
    r.material = m.id;
    r.length = 0.08;
    r.width = 0.08;
    r.thickness = 0.5e-3;
    r.cellsX = 8;
    r.cellsY = 8;
    w.regions = {r};
    return w;
}

FpcmPlate plate()
{
    FpcmPlate p;
    p.length = 0.40;
    p.width = 0.26;
    p.regionX = 0.16;
    p.regionY = 0.09;
    p.youngsModulus = 70e9;  // aluminium, illustrative
    p.poissonRatio = 0.33;
    p.density = 2700.0;
    p.thickness = 1e-3;
    p.lossFactor = 0.002;
    p.substrate = "aluminium (illustrative)";
    p.elementsPerCell = 3;
    p.border = 0.09;     // two flexural wavelengths at 5 kHz
    p.borderLoss = 2.0;  // a numerical absorber, not a material
    return p;
}

FpcmConfiguration uniform(const std::string& kind, double resistance = 0.0)
{
    FpcmConfiguration c;
    c.region = "lens";
    c.frequency = kFrequency;
    for (int i = 0; i < 64; ++i)
        c.cells.push_back({{}, FpcmShunt{kind, 0.0, resistance}});
    return c;
}

const FpcmWaveSource kSource{"line", 0.10, 0.0, 1.0};
const std::vector<FpcmWaveTarget> kTargets = {{"behind", 0.26, 0.11, 0.30, 0.15}, {"upper", 0.26, 0.13, 0.30, 0.17}, {"lower", 0.26, 0.09, 0.30, 0.13}};

}  // namespace

TEST(FpcmWaves, TheFieldIsResolvedAndItsPowerBalances)
{
    // Patches a micrometre thick: the plate is the bare substrate, so its field is the substrate's
    // travelling flexural wave (what the absorbing border leaves of its reflections).
    fpcm::Workspace w = patches();
    w.regions[0].thickness = 1e-6;
    auto f = solvePlateWave(w, uniform("short"), plate(), kSource, kTargets, kFrequency);
    ASSERT_TRUE(f.ok()) << f.message();
    const FpcmWaveField& b = f.value();
    EXPECT_GT(b.elementsPerWavelength, 12.0);
    EXPECT_TRUE(b.warnings.empty()) << b.warnings.front();
    // The source's input power is what the loss factors dissipate.
    EXPECT_GT(b.inputPower, 0.0);
    EXPECT_NEAR(b.dissipatedPower / b.inputPower, 1.0, 1e-6);
    // Downstream of the source the phase advances at the substrate's flexural wavenumber (over four
    // wavelengths: the border's residual reflection ripples it locally).
    const int row = b.nodesY / 2, i0 = int(std::round(0.12 / b.dx)), i1 = int(std::round(0.30 / b.dx));
    double phase = 0.0;
    for (int i = i0; i < i1; ++i)
        phase += std::arg(b.at(i + 1, row) / b.at(i, row));
    const double k = -phase / ((i1 - i0) * b.dx);  // e^{j(omega t - k x)}
    EXPECT_NEAR(k / (2.0 * kPi / b.substrateWavelength), 1.0, 0.05);
}

TEST(FpcmWaves, TheShuntSetsThePatchesStiffnessAndAResistiveBandSuppressesWhatPassesIt)
{
    const fpcm::Workspace w = patches();
    const FpcmPlate p = plate();
    const double area = 1e-4;
    auto shortCell = cellLaminate(w.materials[0], p, 0.5e-3, area, {"short", 0, 0}, kFrequency);
    auto openCell = cellLaminate(w.materials[0], p, 0.5e-3, area, {"open", 0, 0}, kFrequency);
    ASSERT_TRUE(shortCell.ok() && openCell.ok());
    EXPECT_GT(openCell.value().d11.real(), 1.03 * shortCell.value().d11.real());  // the open patch is stiffer
    EXPECT_DOUBLE_EQ(openCell.value().massPerArea, shortCell.value().massPerArea);  // the shunt changes no mass
    // The resistance that maximizes the patch's loss at this frequency (x = omega R C^T = 1 / sqrt(1 - k31^2)).
    auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    const double CT = red.eps33T * 8.8541878128e-12 * area / 0.5e-3;
    const double R = 1.0 / (2.0 * kPi * kFrequency * CT * std::sqrt(1.0 - red.k31Squared));
    auto lossy = cellLaminate(w.materials[0], p, 0.5e-3, area, {"resistance", 0, R}, kFrequency);
    ASSERT_TRUE(lossy.ok());
    EXPECT_GT(lossy.value().d11.imag() / lossy.value().d11.real(), 10.0 * p.lossFactor);
    // The baseline (short) and the resistive band: the energy behind the band falls, the power still balances.
    auto base = solvePlateWave(w, uniform("short"), p, kSource, kTargets, kFrequency);
    auto band = solvePlateWave(w, uniform("resistance", R), p, kSource, kTargets, kFrequency);
    ASSERT_TRUE(base.ok() && band.ok()) << base.message() << band.message();
    EXPECT_NEAR(band.value().dissipatedPower / band.value().inputPower, 1.0, 1e-6);
    auto cmp = compareWaveFields(base.value(), band.value(), {"search", 0.25, 0.09, 0.31, 0.17});
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    const FpcmTargetComparison* behind = nullptr;
    for (const auto& t : cmp.value().targets)
        if (t.id == "behind")
            behind = &t;
    ASSERT_NE(behind, nullptr);
    EXPECT_GT(behind->suppression, 0.05) << behind->baseline << " " << behind->configured;
    EXPECT_LT(behind->suppression, 1.0);
}

TEST(FpcmWaves, ASecondConfigurationBendsTheWave)
{
    const fpcm::Workspace w = patches();
    const FpcmPlate p = plate();
    // Open (stiffer, faster) patches in the upper half, short ones in the lower: the wavefront
    // turns towards the slower half.
    FpcmConfiguration split = uniform("short");
    for (int iy = 4; iy < 8; ++iy)
        for (int ix = 0; ix < 8; ++ix)
            split.cells[size_t(iy * 8 + ix)].shunt = FpcmShunt{"open", 0, 0};
    auto base = solvePlateWave(w, uniform("short"), p, kSource, kTargets, kFrequency);
    auto bent = solvePlateWave(w, split, p, kSource, kTargets, kFrequency);
    ASSERT_TRUE(base.ok() && bent.ok());
    const double before = base.value().targetEnergy.at("lower") / base.value().targetEnergy.at("upper");
    const double after = bent.value().targetEnergy.at("lower") / bent.value().targetEnergy.at("upper");
    EXPECT_NEAR(before, 1.0, 0.05);  // the baseline is symmetric
    EXPECT_GT(after, 1.02 * before) << before << " -> " << after;
    // The prestress mechanism is refused: the plate has no geometric stiffness.
    fpcm::Workspace driven = w;
    driven.materials[0].mechanism = "piezoelectric.induced-strain";
    driven.materials[0].controls = {{"voltage", "electric-potential", "V", ""}};
    EXPECT_FALSE(solvePlateWave(driven, uniform("short"), p, kSource, kTargets, kFrequency).ok());
}
