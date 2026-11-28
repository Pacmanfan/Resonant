// Manufacturing awareness (RES-FAM-015, RES-FAM-022): violations against the stated
// constraints, the residual stress built in at the process temperature and its margins,
// the substrate a process is applied onto, aspect ratios, tolerances a process cannot
// hold, the unassessed items, and the idealized architecture never reported feasible.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "matter/Manufacturing.h"

#include <gtest/gtest.h>

using namespace matter_test;
using namespace resonant::matter;

namespace {

std::vector<ResidualStress> residual(const Architecture& a, const MaterialLibrary& lib)
{
    std::vector<ResidualStress> out;
    for (const json& r : coupling::processResidualStresses(a, lib))
        if (r.contains("stress"))
            out.push_back({r["interface"].get<std::string>(), r["layer"].get<std::string>(), r["stress"].get<double>(), r["temperature"].get<double>(),
                           r["basis"].get<std::string>()});
    return out;
}

bool has(const std::vector<Issue>& issues, const std::string& code, const std::string& element = "")
{
    for (const auto& i : issues)
        if (i.code == code && (element.empty() || i.element == element))
            return true;
    return false;
}

}  // namespace

TEST(MatterManufacturing, AFilmCrystallizedOnSteelDelaminatesAndTheBondedPlateDoesNot)
{
    auto p = example("b-energy-converter.resonant");
    const Architecture film = architecture(*p, "arch-film");
    const auto rs = residual(film, p->materials);
    ASSERT_FALSE(rs.empty());
    double worst = 0.0;
    for (const auto& r : rs)
        if (r.interface == "i-electrode-pzt")
            worst = r.stress;
    // PZT (4e-6 /K) on steel (16e-6 /K) cooled from 923 K: hundreds of MPa.
    EXPECT_GT(worst, 3e8) << worst;
    const ManufacturingCheck f = checkManufacturing(film, rs);
    EXPECT_EQ(f.status, "infeasible");
    EXPECT_TRUE(has(f.violations, "delamination-risk", "i-electrode-pzt"));
    EXPECT_TRUE(has(f.violations, "residual-stress", "i-electrode-pzt"));
    // The bonded plate, cured at 393 K, stays within its limits.
    const Architecture bonded = architecture(*p, "arch-bonded");
    const ManufacturingCheck b = checkManufacturing(bonded, residual(bonded, p->materials));
    for (const auto& v : b.violations)
        ADD_FAILURE() << v.message;
    EXPECT_NE(b.status, "infeasible");
    EXPECT_TRUE(has(b.unassessed, "no-temperature-limit", "electrode-bottom")) << "a missing limit is reported, not assumed";
    // A hot cure at 393 K would build the steel - PZT mismatch into the plate.
    Architecture hot = bonded;
    for (auto& proc : hot.processes)
        if (proc.id == "proc-lam")
            proc.constraints["temperature"] = 393.0;
    const ManufacturingCheck h = checkManufacturing(hot, residual(hot, p->materials));
    EXPECT_EQ(h.status, "infeasible");
    EXPECT_TRUE(has(h.violations, "residual-stress", "i-electrode-pzt"));
}

TEST(MatterManufacturing, ThicknessFeatureMaterialAndSequenceViolations)
{
    auto p = example("b-energy-converter.resonant");
    Architecture a = architecture(*p, "arch-film");
    a.stack("st-beam")->layers[2].thickness = 8e-6;  // above the sol-gel limit of 5 um
    EXPECT_TRUE(has(checkManufacturing(a).violations, "layer-too-thick", "pzt.0"));
    a = architecture(*p, "arch-film");
    a.stack("st-beam")->layers[0].thickness = 2e-4;  // below the printable wall of 0.3 mm
    EXPECT_TRUE(has(checkManufacturing(a).violations, "layer-too-thin", "substrate.0"));
    a = architecture(*p, "arch-film");
    a.stack("st-beam")->layers[3].pattern.gap = 5e-5;  // a gap below the mask's 100 um
    a.stack("st-beam")->layers[3].pattern.segments = 2;
    EXPECT_TRUE(has(checkManufacturing(a).violations, "feature-too-small", "electrode-top.0"));
    a = architecture(*p, "arch-film");
    a.region("electrode-bottom")->materialClass = "ceramic";
    EXPECT_TRUE(has(checkManufacturing(a).violations, "incompatible-material", "electrode-bottom"));
    // A process too hot for a layer made before it.
    a = architecture(*p, "arch-film");
    a.region("substrate")->limits["maxTemperature"] = 800.0;
    const ManufacturingCheck hot = checkManufacturing(a);
    EXPECT_TRUE(has(hot.violations, "process-too-hot", "substrate.0"));
    a = architecture(*p, "arch-film");
    a.processes.push_back({"proc-x", "x", "levitation", json::object(), json::object(), ""});
    EXPECT_TRUE(has(checkManufacturing(a).violations, "unknown-process"));
    // A tolerance tighter than the process repeatability cannot be met: a violation.
    a = architecture(*p, "arch-bonded");
    a.stack("st-beam")->layers[0].thicknessUncertainty = 1e-6;  // 0.2 % of 0.5 mm, against 5 % repeatability
    EXPECT_TRUE(has(checkManufacturing(a).violations, "tolerance-not-achievable", "substrate.0"));
    a.stack("st-beam")->layers[0].thicknessUncertainty = 3e-5;  // 6 %: holds
    EXPECT_FALSE(has(checkManufacturing(a).violations, "tolerance-not-achievable"));
    EXPECT_NE(findProcessKind("atomic-layer-deposition"), nullptr);
    EXPECT_EQ(findProcessKind("levitation"), nullptr);
}

TEST(MatterManufacturing, IdealizedArchitecturesAreNeverReportedFeasible)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    const ManufacturingCheck c = checkManufacturing(architecture(*p, "arch-fgm"));
    EXPECT_EQ(c.status, "not-assessed");
    EXPECT_TRUE(has(c.unassessed, "idealized-field", "fld-alumina"));
    EXPECT_TRUE(has(c.unassessed, "no-process", "graded"));
    EXPECT_TRUE(has(c.notes, "idealized"));
}

TEST(MatterManufacturing, SubstrateAspectRatioAndTheMarginsOfTheBuiltInStress)
{
    auto p = example("b-energy-converter.resonant");
    // What a process can be applied onto: the CVD coating onto the gold electrode below it.
    Architecture a = architecture(*p, "arch-bonded");
    for (auto& proc : a.processes)
        if (proc.id == "proc-cvd")
            proc.constraints["substrateClasses"] = json::array({"polymer"});
    EXPECT_TRUE(has(checkManufacturing(a).violations, "incompatible-substrate", "encapsulation.0"));
    for (auto& proc : a.processes)
        if (proc.id == "proc-cvd")
            proc.constraints["substrateClasses"] = json::array({"polymer", "metal"});
    EXPECT_FALSE(has(checkManufacturing(a).violations, "incompatible-substrate"));
    a.region("electrode-top")->materialClass.clear();
    EXPECT_TRUE(has(checkManufacturing(a).unassessed, "no-substrate-class", "electrode-top.0"));
    // A printed pillar 50 um wide and 0.5 mm tall: ten to one, beyond a limit of five.
    a = architecture(*p, "arch-bonded");
    a.region("substrate")->extent = "subvolume";
    a.region("substrate")->subvolume = {{"min", {0.0, 0.0, 0.0}}, {"max", {5e-5, 5e-5, 5e-4}}};
    for (auto& proc : a.processes)
        if (proc.id == "proc-pbf")
            proc.constraints["maxAspectRatio"] = 5.0;
    const ManufacturingCheck tall = checkManufacturing(a);
    EXPECT_TRUE(has(tall.violations, "aspect-ratio-too-high", "substrate"));
    EXPECT_TRUE(has(tall.violations, "feature-too-small", "substrate"));
    // Pattern lines: the electrode's thickness over the width of its lines and gaps.
    a = architecture(*p, "arch-bonded");
    a.stack("st-beam")->layers[4].pattern.featureSize = 2e-4;
    a.stack("st-beam")->layers[4].pattern.gap = 2e-4;
    for (auto& proc : a.processes)
        if (proc.id == "proc-patterned")
            proc.constraints["maxAspectRatio"] = 0.004;  // 1 um / 200 um = 0.005
    EXPECT_TRUE(has(checkManufacturing(a).violations, "aspect-ratio-too-high", "electrode-top.0"));
    // The margins: the hot cure's built-in stress against its limit, and the bonded plate's.
    const Architecture bonded = architecture(*p, "arch-bonded");
    const ManufacturingCheck b = checkManufacturing(bonded, residual(bonded, p->materials));
    ASSERT_TRUE(b.residualStressMargin);
    EXPECT_GT(*b.residualStressMargin, 1.0);
    ASSERT_TRUE(b.interfaceMargin);
    EXPECT_GT(*b.interfaceMargin, 1.0);
    Architecture hot = bonded;
    for (auto& proc : hot.processes)
        if (proc.id == "proc-lam")
            proc.constraints["temperature"] = 393.0;
    const ManufacturingCheck h = checkManufacturing(hot, residual(hot, p->materials));
    ASSERT_TRUE(h.residualStressMargin);
    EXPECT_LT(*h.residualStressMargin, 1.0);  // the violation, as a margin below one
    EXPECT_LT(*h.residualStressMargin, *b.residualStressMargin);
    EXPECT_TRUE(h.toJson()["margins"].contains("residualStress"));
}

TEST(MatterManufacturing, TheTolerancesOfAStackAreTheProcessesStatedRepeatability)
{
    auto p = example("b-energy-converter.resonant");
    const Architecture a = architecture(*p, "arch-bonded");
    const auto tolerances = processTolerances(a, "st-beam");
    // Printed substrate (5 %) and patterned electrode (10 %) state a repeatability; lamination and CVD do not.
    ASSERT_EQ(tolerances.size(), 2u);
    EXPECT_EQ(tolerances[0].layerId, "substrate.0");
    EXPECT_DOUBLE_EQ(tolerances[0].relative, 0.05);
    EXPECT_NE(tolerances[0].source.find("repeatability"), std::string::npos);
    EXPECT_EQ(tolerances[1].layerId, "electrode-top.0");
    EXPECT_DOUBLE_EQ(tolerances[1].relative, 0.1);
    EXPECT_TRUE(processTolerances(a, "no-such-stack").empty());
}

