// Engineered structures for the existing displays (RES-META-030): the steady field of a focusing experiment
// as an acoustic field result with actual solver values at the right places; difference maps and totals for
// comparisons; the structure's outline with cells, regions, defects, gradings and resonators.
#include "fdtd/StructureDisplay.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::metastructure;

namespace {

acoustics::StructureMaterial air()
{
    acoustics::StructureMaterial m;
    m.id = "air";
    m.name = "Air";
    m.density = 1.2;
    m.soundSpeed = 343.0;
    return m;
}

acoustics::ScalarMap map(int nx, int ny, double dx, double level, double bump, const Vec3& at)
{
    acoustics::ScalarMap m;
    m.nx = nx;
    m.ny = ny;
    m.dx = dx;
    m.quantity = "energy density";
    m.unit = "J/m^3";
    m.values.resize(static_cast<size_t>(nx) * static_cast<size_t>(ny));
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const Vec3 d = m.centre(i, j) - at;
            m.values[static_cast<size_t>(i + nx * j)] = level + bump * std::exp(-d.squaredNorm() / 1e-4);
        }
    return m;
}

}  // namespace

TEST(StructureDisplay, TheSteadyFieldIsAnAcousticFieldResultWithTheSolversValuesAtTheirPlaces)
{
    // A small experiment: a plane wave in air with a rigid rod, 4 kHz.
    Assembly rod;
    rod.cell = circularInclusionCell(Lattice::square(0.02), 0.006, "air", "");
    rod.cell.regions[0].treatment = "rigid";
    rod.origin = Vec3(0.06, -0.01, 0.0);
    acoustics::StructureMaterials materials;
    materials.byId.emplace("air", air());
    fdtd::FocusOptions o;
    o.frequencyHz = 4000.0;
    o.cellSize = 2e-3;
    o.regionMin = Vec3(0.0, -0.05, 0.0);
    o.regionMax = Vec3(0.16, 0.05, 0.0);
    o.sourcePosition = Vec3(0.02, 0.0, 0.0);
    o.background = air();
    o.target.label = "target";
    o.target.centre = Vec3(0.12, 0.0, 0.0);
    o.target.radius = 0.01;
    o.reference.label = "reference";
    o.reference.centre = Vec3(0.12, 0.035, 0.0);
    o.reference.radius = 0.01;
    const auto result = fdtd::focusingResponse(rod, materials, o);
    ASSERT_TRUE(result) << result.message();
    const fdtd::FocusResult& r = result.value();
    const auto field = fdtd::fieldResultOf(r, air());
    ASSERT_TRUE(field) << field.message();
    const acoustics::FieldResult& f = *field.value();
    EXPECT_EQ(f.kind(), "acoustic.field");
    EXPECT_EQ(f.frequencyHz, 4000.0);
    EXPECT_EQ(f.frame.nu, r.nx);
    EXPECT_EQ(f.frame.nv, r.ny);
    ASSERT_EQ(f.pressure.size(), r.field.size());
    // Sample (i, j) is the solver's value at the centre of cell (i, j).
    for (const auto& [i, j] : {std::pair<int, int>{0, 0}, {17, 9}, {r.nx - 1, r.ny - 1}, {40, 25}}) {
        const size_t n = static_cast<size_t>(i) + static_cast<size_t>(r.nx) * static_cast<size_t>(j);
        EXPECT_NEAR(f.pressure[f.frame.index(i, j, 0)].real(), r.field[n].real(), 1e-6 * (1.0 + std::abs(r.field[n])));
        EXPECT_NEAR(f.pressure[f.frame.index(i, j, 0)].imag(), r.field[n].imag(), 1e-6 * (1.0 + std::abs(r.field[n])));
        EXPECT_TRUE(f.frame.point(i, j, 0).isApprox(r.energy.centre(i, j), 1e-12));
    }
    // Inside the rigid rod the pressure is zero, and the result says what the field is.
    const int ci = static_cast<int>((0.07 - 0.0) / 2e-3), cj = static_cast<int>((0.0 + 0.05) / 2e-3);
    EXPECT_EQ(std::abs(f.pressure[f.frame.index(ci, cj, 0)]), 0.0f);
    EXPECT_GT(f.statistics.maxMagnitude, 0.0);
    EXPECT_GE(f.assumptions.size(), 3u);
    // The reference run as a second field, for the existing comparison of two fields.
    const auto reference = fdtd::fieldResultOf(r, air(), true);
    ASSERT_TRUE(reference) << reference.message();
    EXPECT_GT(std::abs(reference.value()->pressure[reference.value()->frame.index(ci, cj, 0)]), 0.0f);
    // Behind the rod the two fields differ: a shadow, as a difference map with its numbers.
    const auto comparison = fdtd::compareMaps(r.energy, r.referenceEnergy);
    ASSERT_TRUE(comparison) << comparison.message();
    EXPECT_LT(comparison.value().largestDecrease, 0.0);
    EXPECT_EQ(comparison.value().difference.values.size(), r.energy.values.size());
    fdtd::FocusResult none;
    EXPECT_FALSE(fdtd::fieldResultOf(none, air()));
    EXPECT_FALSE(fdtd::fieldResultOf(none, air(), true));
}

TEST(StructureDisplay, DifferenceMapsAndTotalsCompareTwoResultsOnTheSameGrid)
{
    const acoustics::ScalarMap a = map(60, 40, 1e-3, 2.0, 5.0, Vec3(0.02, 0.02, 0.0));
    const acoustics::ScalarMap b = map(60, 40, 1e-3, 2.0, 0.0, Vec3::Zero());
    const auto c = fdtd::compareMaps(a, b);
    ASSERT_TRUE(c) << c.message();
    EXPECT_NEAR(c.value().largestIncrease, 5.0, 0.05);  // the bump's top lies between cell centres
    EXPECT_NEAR(c.value().largestIncreaseAt.x(), 0.02, 1e-3);
    EXPECT_NEAR(c.value().largestDecrease, 0.0, 1e-6);  // nowhere lower: the bump's far tail
    EXPECT_NEAR(c.value().meanB, 2.0, 1e-12);
    EXPECT_NEAR(c.value().totalB, 2.0 * 60e-3 * 40e-3, 1e-12);
    EXPECT_NEAR(c.value().totalA - c.value().totalB, 5.0 * 3.14159265 * 1e-4, 0.02 * 5.0 * 3.14159265 * 1e-4);  // the bump's integral
    EXPECT_NEAR(c.value().ratio.values[static_cast<size_t>(20 + 60 * 20)], 3.5, 0.02);
    EXPECT_EQ(c.value().toJson()["grid"]["nx"], 60);
    // Different grids are not compared.
    EXPECT_FALSE(fdtd::compareMaps(a, map(61, 40, 1e-3, 2.0, 0.0, Vec3::Zero())));
    EXPECT_FALSE(fdtd::compareMaps(a, map(60, 40, 2e-3, 2.0, 0.0, Vec3::Zero())));
}

TEST(StructureDisplay, TheOutlineListsCellsRegionsDefectsGradingsAndResonators)
{
    Assembly s;
    s.cell = circularInclusionCell(Lattice::square(0.02), 0.006, "air", "steel");
    s.cell.resonators.push_back({"h", "helmholtz", Vec3(0.002, 0.002, 0.0), {{"cavityVolume", 1e-6}, {"neckArea", 1e-6}, {"neckLength", 1e-3}}});
    s.counts = {4, 2, 1};
    s.origin = Vec3(0.1, 0.0, 0.0);
    s.defects.push_back({{1, 0, 0}, DefectKind::Missing, {}, std::nullopt, ""});
    s.defects.push_back({{2, 1, 0}, DefectKind::Modified, {{"region/inclusion/radius", 0.003}}, std::nullopt, ""});
    const nlohmann::json outline = fdtd::structureOutline(s.resolve().value(), s);
    ASSERT_EQ(outline["cells"].size(), 8u);
    EXPECT_EQ(outline["regions"].size(), 7u);     // one cell is missing its rod
    EXPECT_EQ(outline["resonators"].size(), 7u);  // and its resonator
    EXPECT_EQ(outline["cells"][1]["change"], "missing");
    EXPECT_EQ(outline["cells"][6]["change"], "modified");
    EXPECT_EQ(outline["cells"][0]["change"], "");
    EXPECT_NEAR(outline["cells"][3]["origin"][0].get<double>(), 0.16, 1e-12);
    EXPECT_EQ(outline["cells"][0]["translations"].size(), 2u);
    // The modified rod is the small one, at the centre of its cell.
    bool found = false;
    for (const auto& r : outline["regions"])
        if (r["cell"] == nlohmann::json::array({2, 1, 0})) {
            found = true;
            EXPECT_NEAR(r["shape"]["radius"].get<double>(), 0.003, 1e-12);
            EXPECT_NEAR(r["shape"]["centre"][0].get<double>(), 0.15, 1e-12);
            EXPECT_NEAR(r["shape"]["centre"][1].get<double>(), 0.03, 1e-12);
            EXPECT_EQ(r["material"], "steel");
        }
    EXPECT_TRUE(found);
    EXPECT_NEAR(outline["boundsMax"][0].get<double>(), 0.18, 1e-12);
    // A graded assembly marks its cells as graded.
    Assembly g;
    g.cell = circularInclusionCell(Lattice::square(0.02), 0.004, "air", "steel");
    g.counts = {3, 1, 1};
    Grading grading;
    grading.parameter = "region/inclusion/radius";
    grading.start = 0.003;
    grading.end = 0.006;
    g.gradings.push_back(grading);
    const nlohmann::json graded = fdtd::structureOutline(g.resolve().value(), g);
    EXPECT_EQ(graded["cells"][0]["change"], "graded");
    EXPECT_NEAR(graded["regions"][2]["shape"]["radius"].get<double>(), 0.006, 1e-12);
    EXPECT_TRUE(graded.contains("legend"));
}
