// Focusing by engineered structures (RES-META-024): the design relations against the Bloch analysis and
// their own definitions; a graded-index lens of rods focusing a plane wave in the full-wave solver, with the
// computed focus compared with (not replaced by) the ray estimate; the reference run; a flat (phase-gradient)
// lens; frequency sensitivity; refusals.
#include "acoustics/BlochAcoustics.h"
#include "acoustics/GradedIndexDesign.h"
#include "fdtd/FocusExperiment.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kC = 343.0;

StructureMaterial fluid(const std::string& id, double density, double speed)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, kC), fluid("steel", 7800.0, 5900.0)})
        m.byId.emplace(s.id, s);
    return m;
}

MeasureRegion circle(const std::string& label, const Vec3& centre, double radius)
{
    MeasureRegion r;
    r.label = label;
    r.centre = centre;
    r.radius = radius;
    return r;
}

// A lens of `columns` x 21 rods (a = 10 mm) whose front face is at x = 0.06 m, centred on y = 0, in a region
// with a plane source at x = 0.02 m.
struct Scene {
    RodLensDesign design;
    Assembly lens;
    fdtd::FocusOptions options;
    double rear = 0.0;
};

Scene scene(const RodLensDesign& design, double frequency, double targetDistance)
{
    Scene s;
    s.design = design;
    s.lens = design.assembly("air", "", true);
    s.lens.origin = Vec3(0.06, -0.5 * design.rows * design.latticeConstant, 0.0);
    s.rear = 0.06 + design.thickness;
    s.options.frequencyHz = frequency;
    s.options.cellSize = 1.25e-3;
    s.options.regionMin = Vec3(0.0, -0.15, 0.0);
    s.options.regionMax = Vec3(0.4, 0.15, 0.0);
    s.options.source = "plane";
    s.options.sourcePosition = Vec3(0.02, 0.0, 0.0);
    s.options.background = fluid("air", 1.2, kC);
    s.options.target = circle("target", Vec3(s.rear + targetDistance, 0.0, 0.0), 0.012);
    s.options.reference = circle("reference", Vec3(s.rear + targetDistance, 0.09, 0.0), 0.012);
    return s;
}

}  // namespace

TEST(GradedIndexDesign, RelationsAgreeWithTheBlochAnalysisAndTheirDefinitions)
{
    // The index of long waves across rigid rods (Rayleigh's form) against the plane-wave Bloch analysis of
    // dense rods, from sparse to nearly touching; for small fill it is the mixing rule sqrt(1 + f).
    EXPECT_NEAR(rigidRodIndex(0.05), std::sqrt(1.05), 1e-3);
    EXPECT_EQ(rigidRodIndex(0.0), 1.0);
    for (double r : {0.002, 0.003, 0.0045}) {
        const double a = 0.01, f = kPi * r * r / (a * a);
        const UnitCell cell = circularInclusionCell(Lattice::square(a), r, "air", "steel");
        const auto speed = longWaveSpeed(cell, materials(), Vec3::UnitX());
        ASSERT_TRUE(speed) << speed.message();
        EXPECT_NEAR(kC / speed.value(), rigidRodIndex(f), 0.01 * rigidRodIndex(f)) << r;
        EXPECT_NEAR(rigidRodFillForIndex(rigidRodIndex(f)), f, 1e-12);
    }
    // Hyperbolic secant lens: the largest rods on the axis, the smallest at the edge rows, symmetric.
    const auto sech = designSechRodLens(0.01, 21, 8, 0.0045, 0.0015, kC);
    ASSERT_TRUE(sech) << sech.message();
    const RodLensDesign& d = sech.value();
    ASSERT_EQ(d.radii.size(), 21u);
    EXPECT_NEAR(d.radii[10], 0.0045, 1e-12);
    EXPECT_NEAR(d.radii[0], 0.0015, 1e-9);
    EXPECT_NEAR(d.radii[20], 0.0015, 1e-9);
    for (int j = 0; j < 10; ++j) {
        EXPECT_LT(d.radii[static_cast<size_t>(j)], d.radii[static_cast<size_t>(j) + 1]);
        EXPECT_NEAR(d.radii[static_cast<size_t>(j)], d.radii[static_cast<size_t>(20 - j)], 1e-12);
    }
    EXPECT_NEAR(d.centreIndex, rigidRodIndex(kPi * 0.45 * 0.45), 1e-12);
    EXPECT_GT(d.centreIndex, std::sqrt(1.0 + kPi * 0.45 * 0.45));  // above the mixing rule at this fill
    for (size_t j = 0; j < 21; ++j)
        EXPECT_NEAR(d.indices[j], d.centreIndex / std::cosh(d.alpha * d.rowHeights[j]), 1e-12);
    EXPECT_NEAR(d.alpha, std::acosh(d.centreIndex / d.edgeIndex) / 0.1, 1e-12);
    // Ray relation: y(x) = y0 cos(alpha x) inside; behind the lens the ray leaves with the slope n0 times its
    // slope inside and meets the axis at 1 / (n0 alpha tan(alpha d)).
    EXPECT_NEAR(d.designFocalDistance, 1.0 / (d.centreIndex * d.alpha * std::tan(d.alpha * 0.08)), 1e-12);
    EXPECT_GT(d.designFocalDistance, 0.0);
    EXPECT_NEAR(d.longWaveLimitHz, kC / 0.04, 1e-9);
    EXPECT_EQ(sechBackFocalDistance(1.2, 0.0, 0.1), std::numeric_limits<double>::infinity());
    EXPECT_LT(sechBackFocalDistance(1.2, 20.0, 0.1), 0.0);  // alpha d > pi / 2: the focus lies inside
    // The lens as an assembly: 8 x 21 cells, radii graded across the rows, rods rigid.
    const Assembly lens = d.assembly("air", "", true);
    ASSERT_TRUE(lens.valid());
    EXPECT_EQ(lens.counts, (std::array<int, 3>{8, 21, 1}));
    EXPECT_NEAR(lens.cellAt(3, 10).value().regions[0].shape.radius, 0.0045, 1e-12);
    EXPECT_NEAR(lens.cellAt(7, 0).value().regions[0].shape.radius, 0.0015, 1e-9);
    EXPECT_EQ(lens.cellAt(0, 5).value().regions[0].treatment, "rigid");

    // Flat lens: the phase relation holds row by row: (n0 - n(y)) t = sqrt(F^2 + y^2) - F.
    const auto flat = designFlatRodLens(0.01, 21, 12, 0.0045, 0.0015, 0.2, kC);
    ASSERT_TRUE(flat) << flat.message();
    for (size_t j = 0; j < 21; ++j) {
        const double y = flat.value().rowHeights[j];
        EXPECT_NEAR((flat.value().centreIndex - flat.value().indices[j]) * 0.12, std::hypot(0.2, y) - 0.2, 1e-12);
        EXPECT_GE(flat.value().radii[j], 0.0015 - 1e-9);
    }
    // A focus too close for the rods' index range is refused, with the numbers.
    const auto tooClose = designFlatRodLens(0.01, 21, 4, 0.0045, 0.0015, 0.05, kC);
    ASSERT_FALSE(tooClose);
    EXPECT_NE(tooClose.message().find("index range"), std::string::npos);
    EXPECT_FALSE(designSechRodLens(0.01, 21, 8, 0.006, 0.0015, kC));   // rods would touch
    EXPECT_FALSE(designSechRodLens(0.01, 2, 8, 0.0045, 0.0015, kC));
    EXPECT_FALSE(designSechRodLens(0.01, 21, 8, 0.0045, 0.0, kC));
    EXPECT_FALSE(designFlatRodLens(0.01, 21, 12, 0.0045, 0.0015, -1.0, kC));
}

TEST(StructureFocusing, AGradedRodLensConcentratesAPlaneWaveWhereTheFieldSaysNotWhereTheRaysSay)
{
    // Rods up to 3.5 mm: larger ones would give a stronger index gradient, but a row of them reflects more
    // than it delays (their effective impedance grows faster than their index), and the focus weakens.
    const auto design = designSechRodLens(0.01, 21, 8, 0.0035, 0.0015, kC);
    ASSERT_TRUE(design) << design.message();
    const double rayFocus = design.value().designFocalDistance;
    // The ray relation puts the focus 0.36 m behind this lens, outside the computed region. The target is
    // first placed 0.1 m behind the lens, a guess to be checked against the field.
    EXPECT_NEAR(rayFocus, 0.362, 0.005);
    Scene s = scene(design.value(), 5000.0, 0.1);
    const auto result = fdtd::focusingResponse(s.lens, materials(), s.options);
    ASSERT_TRUE(result) << result.message();
    const fdtd::FocusResult& r = result.value();
    ASSERT_TRUE(r.hasReference);
    EXPECT_EQ(r.nx, 320);
    EXPECT_EQ(r.ny, 240);
    EXPECT_GT(r.grid.rigidCells, 0u);
    EXPECT_LT(r.steadiness, 0.05);
    // Where the energy density actually peaks on the axis behind the lens.
    MeasureRegion behind;
    behind.label = "behind the lens";
    behind.shape = "rectangle";
    behind.centre = Vec3(0.5 * (s.rear + 0.39), 0.0, 0.0);
    behind.halfSize = Vec3(0.5 * (0.39 - s.rear) - 0.005, 0.03, 0.0);
    const auto found = focusMetrics(r.energy, s.options.target, s.options.reference, &behind);
    ASSERT_TRUE(found) << found.message();
    const double focus = found.value().peakPosition.x() - s.rear;
    // On the axis (the lens and the source are symmetric), behind the lens, and closer than the ray focus:
    // a lens three wavelengths wide focuses short of its geometric focus.
    EXPECT_NEAR(found.value().peakPosition.y(), 0.0, 1.5 * r.dx);
    EXPECT_GT(focus, 0.0);
    EXPECT_LT(focus, rayFocus);
    EXPECT_GT(focus, 0.15 * rayFocus);
    // The spot is diffraction limited: about a wavelength across (68.6 mm), not a point.
    const double wavelength = kC / 5000.0;
    EXPECT_TRUE(found.value().spotBoundedY);
    EXPECT_GT(found.value().spotWidthY, 0.4 * wavelength);
    EXPECT_LT(found.value().spotWidthY, 1.5 * wavelength);

    // The gain is the target's mean energy density with the structure over the same without it.
    EXPECT_NEAR(r.gain, r.metrics.targetMean / r.referenceMetrics.targetMean, 1e-12);
    // The target at the computed focus, on the same two fields (the field does not depend on where the target
    // is measured): the lens raises the energy density there over the run without it.
    const MeasureRegion atFocus = circle("target", Vec3(s.rear + focus, 0.0, 0.0), 0.012);
    const auto withLens = focusMetrics(r.energy, atFocus, s.options.reference);
    const auto without = focusMetrics(r.referenceEnergy, atFocus, s.options.reference);
    ASSERT_TRUE(withLens && without);
    EXPECT_GT(withLens.value().targetMean / without.value().targetMean, 2.0);
    EXPECT_GT(withLens.value().concentrationRatio, without.value().concentrationRatio);
    // The reference run is the plane wave alone: no concentration, a ratio near one.
    EXPECT_NEAR(without.value().concentrationRatio, 1.0, 0.25);
    EXPECT_NEAR(r.referenceMetrics.concentrationRatio, 1.0, 0.25);
    const nlohmann::json j = r.toJson();
    EXPECT_TRUE(j.contains("referenceMetrics"));
    EXPECT_GE(j["definitions"].size(), 9u);
    EXPECT_FALSE(j.contains("field"));
    EXPECT_EQ(r.toJson(true)["field"]["energyDensity"].size(), static_cast<size_t>(r.nx) * static_cast<size_t>(r.ny));

    // An empty structure changes nothing: gain one. (The comparison is between two computed fields; a coarser
    // grid is enough to show it.)
    Assembly nothing;
    nothing.cell.lattice = Lattice::square(0.01);
    nothing.cell.matrixMaterialId = "air";
    nothing.counts = {8, 21, 1};
    nothing.origin = s.lens.origin;
    Scene coarse = scene(design.value(), 5000.0, focus);
    coarse.options.cellSize = 2.5e-3;
    const auto unchanged = fdtd::focusingResponse(nothing, materials(), coarse.options);
    ASSERT_TRUE(unchanged) << unchanged.message();
    EXPECT_NEAR(unchanged.value().gain, 1.0, 1e-9);
    EXPECT_NEAR(unchanged.value().peakGain, 1.0, 1e-9);
}

TEST(StructureFocusing, FrequencySensitivityAndRefusals)
{
    const auto design = designSechRodLens(0.01, 21, 8, 0.0035, 0.0015, kC);
    ASSERT_TRUE(design);
    Scene s = scene(design.value(), 5000.0, 0.05);
    s.options.cellSize = 0.0;
    s.options.pointsPerWavelength = 40.0;  // of the highest frequency of the sweep
    const auto sweep = fdtd::focusingSweep(s.lens, materials(), s.options, {3000.0, 5000.0, 7000.0});
    ASSERT_TRUE(sweep) << sweep.message();
    ASSERT_EQ(sweep.value().gain.size(), 3u);
    for (double g : sweep.value().gain)
        EXPECT_GT(g, 0.5);
    ASSERT_TRUE(sweep.value().rangeAvailable);
    EXPECT_GE(sweep.value().range.bestValue, sweep.value().gain[0]);
    EXPECT_EQ(sweep.value().toJson()["gain"].size(), 3u);
    EXPECT_FALSE(fdtd::focusingSweep(s.lens, materials(), s.options, {5000.0}));
    EXPECT_FALSE(fdtd::focusingSweep(s.lens, materials(), s.options, {5000.0, 4000.0}));

    Scene bad = scene(design.value(), 5000.0, 0.05);
    bad.options.frequencyHz = 0.0;
    EXPECT_FALSE(fdtd::focusingResponse(bad.lens, materials(), bad.options));
    bad = scene(design.value(), 5000.0, 0.05);
    bad.options.cellSize = 0.02;  // 3.4 cells per wavelength
    auto r = fdtd::focusingResponse(bad.lens, materials(), bad.options);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("cells per wavelength"), std::string::npos);
    bad = scene(design.value(), 5000.0, 0.05);
    bad.options.sourcePosition = Vec3(-1.0, 0.0, 0.0);
    EXPECT_FALSE(fdtd::focusingResponse(bad.lens, materials(), bad.options));
    bad = scene(design.value(), 5000.0, 0.05);
    bad.options.target.centre = Vec3(5.0, 5.0, 0.0);  // no cell of the field in the target
    EXPECT_FALSE(fdtd::focusingResponse(bad.lens, materials(), bad.options));
    bad = scene(design.value(), 5000.0, 0.05);
    bad.options.source = "beam";
    EXPECT_FALSE(fdtd::focusingResponse(bad.lens, materials(), bad.options));
    bad = scene(design.value(), 5000.0, 0.05);
    bad.options.background = StructureMaterial{};
    EXPECT_FALSE(fdtd::focusingResponse(bad.lens, materials(), bad.options));
}
