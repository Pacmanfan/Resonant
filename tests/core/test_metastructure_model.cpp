// The description of engineered wave structures (RES-META-015, -016): lattices and their reciprocal
// vectors and rotations; unit cells with regions, periodic images, fill fractions, design parameters,
// symmetry and validity; assemblies with defects, gradings, graded cell dimensions and placed cells.
#include "metastructure/CellAssembly.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;

bool has(const std::vector<std::string>& list, const std::string& value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

bool hasCode(const std::vector<CellIssue>& issues, const std::string& code, const std::string& severity = "error")
{
    for (const CellIssue& i : issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

UnitCell squareCell(double a = 0.02, double r = 0.006)
{
    return circularInclusionCell(Lattice::square(a), r, "air", "steel");
}

}  // namespace

TEST(WaveLattice, ReciprocalVectorsMeasuresAndRotations)
{
    const auto custom = Lattice::custom({Vec3(0.03, 0.0, 0.0), Vec3(0.01, 0.02, 0.0)});
    ASSERT_TRUE(custom) << custom.message();
    for (const Lattice& l : {Lattice::chain(0.05), Lattice::square(0.02), Lattice::rectangular(0.02, 0.03), Lattice::triangular(0.02),
                             Lattice::hexagonal(0.02), Lattice::cubic(0.01), custom.value()}) {
        ASSERT_TRUE(l.validate().ok()) << toString(l.kind);
        const auto b = l.reciprocal();
        for (int i = 0; i < l.dimensions; ++i)
            for (int j = 0; j < l.dimensions; ++j)
                EXPECT_NEAR(l.vectors[static_cast<size_t>(i)].dot(b[static_cast<size_t>(j)]), i == j ? 2.0 * kPi : 0.0, 1e-9) << toString(l.kind);
        // The reciprocal vectors lie in the span of the translations.
        if (l.dimensions == 2) {
            for (int j = 0; j < 2; ++j)
                EXPECT_NEAR(b[static_cast<size_t>(j)].dot(l.vectors[0].cross(l.vectors[1]).normalized()), 0.0, 1e-9);
        }
        const Vec3 f(0.3, l.dimensions > 1 ? 0.7 : 0.0, l.dimensions > 2 ? 0.2 : 0.0);
        EXPECT_TRUE(l.fractional(l.position(f)).isApprox(f, 1e-12));
        const auto back = Lattice::fromJson(l.toJson());
        ASSERT_TRUE(back) << back.message();
        EXPECT_TRUE(back.value() == l) << toString(l.kind);
    }
    EXPECT_NEAR(Lattice::chain(0.05).cellMeasure(), 0.05, 1e-15);
    EXPECT_NEAR(Lattice::rectangular(0.02, 0.03).cellMeasure(), 6e-4, 1e-15);
    EXPECT_NEAR(Lattice::triangular(0.02).cellMeasure(), 0.02 * 0.02 * std::sqrt(3.0) / 2.0, 1e-15);
    EXPECT_NEAR(Lattice::cubic(0.01).cellMeasure(), 1e-6, 1e-18);
    EXPECT_EQ(Lattice::square(1.0).rotationOrders(), (std::vector<int>{2, 4}));
    EXPECT_EQ(Lattice::rectangular(1.0, 2.0).rotationOrders(), (std::vector<int>{2}));
    EXPECT_EQ(Lattice::triangular(1.0).rotationOrders(), (std::vector<int>{2, 3, 6}));
    EXPECT_EQ(custom.value().rotationOrders(), (std::vector<int>{2}));
    // A turned lattice keeps its cell and is no longer the named kind.
    const Lattice turned = Lattice::square(0.02).rotated(0.3);
    EXPECT_NEAR(turned.cellMeasure(), 4e-4, 1e-15);
    EXPECT_EQ(turned.kind, LatticeKind::Custom);
    EXPECT_EQ(turned.rotationOrders(), (std::vector<int>{2, 4}));
    EXPECT_EQ(Lattice::hexagonal(1.0).sites().size(), 2u);
    // Refusals.
    EXPECT_FALSE(Lattice::custom({Vec3(1, 0, 0), Vec3(2, 0, 0)}));
    EXPECT_FALSE(Lattice::custom({}));
    EXPECT_FALSE(Lattice::fromJson({{"kind", "square"}, {"a", 0.0}}));
    EXPECT_FALSE(Lattice::fromJson({{"kind", "pentagonal"}, {"a", 1.0}}));
    EXPECT_FALSE(Lattice::fromJson({{"kind", "square"}, {"vectors", {{1.0, 0.0, 0.0}, {0.0, 2.0, 0.0}}}}));  // not square
    EXPECT_TRUE(Lattice::fromJson({{"kind", "rectangular"}, {"vectors", {{1.0, 0.0, 0.0}, {0.0, 2.0, 0.0}}}}));
}

TEST(UnitCell, RegionsPeriodicImagesAndFillFractions)
{
    const double a = 0.02, r = 0.006;
    UnitCell c = squareCell(a, r);
    ASSERT_TRUE(c.valid());
    ASSERT_NE(c.regionAt(Vec3(0.5 * a, 0.5 * a, 0.0)), nullptr);
    EXPECT_EQ(c.regionAt(Vec3(0.5 * a, 0.5 * a, 0.0))->id, "inclusion");
    EXPECT_EQ(c.regionAt(Vec3(0.05 * a, 0.05 * a, 0.0)), nullptr);
    // Any point is reduced into the cell: three cells away it is the same place.
    EXPECT_NE(c.regionAt(Vec3(3.5 * a, -1.5 * a, 0.0)), nullptr);
    EXPECT_NEAR(c.fillFraction("inclusion"), kPi * r * r / (a * a), 1e-15);
    EXPECT_NEAR(c.fillFraction(""), 1.0 - kPi * r * r / (a * a), 1e-15);
    EXPECT_NEAR(c.fillFraction("inclusion", 600), kPi * r * r / (a * a), 2e-3);
    EXPECT_EQ(c.voidFraction(), 0.0);

    // An inclusion centred on the cell's corner is seen at all four corners through its images.
    c.regions[0].shape.centre = Vec3::Zero();
    for (const Vec3& corner : {Vec3(0.001, 0.001, 0), Vec3(a - 0.001, 0.001, 0), Vec3(0.001, a - 0.001, 0), Vec3(a - 0.001, a - 0.001, 0)})
        EXPECT_NE(c.regionAt(corner), nullptr);
    EXPECT_EQ(c.regionAt(Vec3(0.5 * a, 0.5 * a, 0.0)), nullptr);
    EXPECT_NEAR(c.fillFraction("inclusion", 600), kPi * r * r / (a * a), 2e-3);

    // A void and a later region on top of an earlier one.
    UnitCell v = squareCell(a, r);
    v.regions[0].role = RegionRole::Void;
    v.regions[0].materialId.clear();
    EXPECT_NEAR(v.voidFraction(), kPi * r * r / (a * a), 1e-15);
    CellRegion core;
    core.id = "core";
    core.shape.kind = ShapeKind::Circle;
    core.shape.centre = Vec3(0.5 * a, 0.5 * a, 0.0);
    core.shape.radius = 0.5 * r;
    core.materialId = "rubber";
    v.regions.push_back(core);
    EXPECT_EQ(v.regionAt(Vec3(0.5 * a, 0.5 * a, 0.0))->id, "core");
    EXPECT_NEAR(v.voidFraction(500), 0.75 * kPi * r * r / (a * a), 3e-3);
    EXPECT_TRUE(hasCode(v.validate(), "region.overlap", "warning"));
    EXPECT_TRUE(v.valid());

    // One dimension: two layers.
    const UnitCell layers = layeredCell(0.003, 0.001, "water", "steel");
    ASSERT_TRUE(layers.valid());
    EXPECT_EQ(layers.regionAt(Vec3(0.001, 0, 0)), nullptr);
    ASSERT_NE(layers.regionAt(Vec3(0.0035, 0, 0)), nullptr);
    EXPECT_EQ(layers.regionAt(Vec3(0.0035, 0, 0))->materialId, "steel");
    EXPECT_NEAR(layers.fillFraction("layerB"), 0.25, 1e-15);

    // Three dimensions: a sphere in a cube.
    UnitCell cube = circularInclusionCell(Lattice::cubic(0.01), 0.003, "air", "steel");
    ASSERT_TRUE(cube.valid());
    EXPECT_NEAR(cube.fillFraction("inclusion"), 4.0 / 3.0 * kPi * 27e-9 / 1e-6, 1e-15);
    EXPECT_NEAR(cube.fillFraction("inclusion", 80), 4.0 / 3.0 * kPi * 27e-9 / 1e-6, 2e-3);

    // A split ring: the gap is open, the ring closed elsewhere.
    UnitCell ring = squareCell(a, r);
    ring.regions[0].shape.kind = ShapeKind::Annulus;
    ring.regions[0].shape.innerRadius = 0.004;
    ring.regions[0].shape.openingAngle = 0.4;
    ring.regions[0].shape.openingDirection = 0.0;
    ring.regions[0].treatment = "rigid";
    ASSERT_TRUE(ring.valid());
    const Vec3 centre(0.5 * a, 0.5 * a, 0.0);
    EXPECT_EQ(ring.regionAt(centre), nullptr);                             // the cavity
    EXPECT_EQ(ring.regionAt(centre + Vec3(0.005, 0.0, 0.0)), nullptr);     // the gap
    EXPECT_NE(ring.regionAt(centre + Vec3(-0.005, 0.0, 0.0)), nullptr);    // the wall
    EXPECT_NE(ring.regionAt(centre + Vec3(0.0, 0.005, 0.0)), nullptr);
    EXPECT_NEAR(ring.fillFraction("inclusion"), (kPi - 0.2) * (r * r - 0.004 * 0.004) / (a * a), 1e-15);
}

TEST(UnitCell, SymmetryIsFoundFromTheDescriptionAndNotOverstated)
{
    const std::vector<std::string> square = squareCell().symmetries();
    for (const char* s : {"mirror-x", "mirror-y", "inversion", "C4"})
        EXPECT_TRUE(has(square, s)) << s;
    EXPECT_FALSE(has(square, "C3"));
    EXPECT_FALSE(has(square, "C6"));

    const std::vector<std::string> triangular = circularInclusionCell(Lattice::triangular(0.02), 0.006, "air", "steel").symmetries();
    for (const char* s : {"inversion", "C3", "C6", "mirror-y"})
        EXPECT_TRUE(has(triangular, s)) << s;
    EXPECT_FALSE(has(triangular, "C4"));

    // A turned rectangle in a square cell keeps only the inversion.
    UnitCell bar = squareCell();
    bar.regions[0].shape.kind = ShapeKind::Rectangle;
    bar.regions[0].shape.halfSize = Vec3(0.007, 0.002, 0.0);
    bar.regions[0].shape.rotation = 0.35;
    EXPECT_EQ(bar.symmetries(), (std::vector<std::string>{"inversion"}));
    // The same bar through the cell's orientation: the content turns, the lattice stays.
    UnitCell turned = squareCell();
    turned.regions[0].shape.kind = ShapeKind::Rectangle;
    turned.regions[0].shape.halfSize = Vec3(0.007, 0.002, 0.0);
    ASSERT_TRUE(turned.setParameter("orientation", 0.5 * kPi).ok());
    const Vec3 c(0.01, 0.01, 0.0);
    EXPECT_NE(turned.regionAt(c + Vec3(0.0, 0.006, 0.0)), nullptr);  // now long along y
    EXPECT_EQ(turned.regionAt(c + Vec3(0.006, 0.0, 0.0)), nullptr);

    // The honeycomb's cell centre is the middle of a bond: an inversion centre, not a threefold axis.
    const std::vector<std::string> honeycomb = circularInclusionCell(Lattice::hexagonal(0.02), 0.003, "air", "steel").symmetries();
    EXPECT_TRUE(has(honeycomb, "inversion"));
    EXPECT_FALSE(has(honeycomb, "C3"));
    EXPECT_FALSE(has(honeycomb, "C6"));

    // An off-centre inclusion has no symmetry about the cell's centre.
    UnitCell off = squareCell();
    off.regions[0].shape.centre += Vec3(0.002, 0.001, 0.0);
    EXPECT_TRUE(off.symmetries().empty());
}

TEST(UnitCell, DesignParametersWithUnitsAndRefusals)
{
    UnitCell c = squareCell(0.02, 0.006);
    c.resonators.push_back({"r1", "mass-spring", Vec3(0.01, 0.01, 0.0), {{"mass", 0.002}, {"stiffness", 800.0}, {"damping", 0.01}}});
    c.interfaces.push_back({"skin", "inclusion", "", "impedance", {{"impedance", 4.0e5}}, ""});
    ASSERT_TRUE(c.valid());
    const std::vector<std::string> keys = c.parameterKeys();
    for (const char* k : {"lattice.a", "lattice.b", "orientation", "region/inclusion/radius", "region/inclusion/x", "resonator/r1/mass",
                          "resonator/r1/stiffness", "interface/skin/impedance"})
        EXPECT_TRUE(has(keys, k)) << k;
    for (const std::string& k : keys)
        EXPECT_TRUE(c.parameter(k)) << k;
    EXPECT_EQ(c.parameterUnit("lattice.a"), "m");
    EXPECT_EQ(c.parameterUnit("region/inclusion/radius"), "m");
    EXPECT_EQ(c.parameterUnit("resonator/r1/stiffness"), "N/m");
    EXPECT_EQ(c.parameterUnit("interface/skin/impedance"), "Pa s/m");
    EXPECT_EQ(c.parameterUnit("orientation"), "rad");

    ASSERT_TRUE(c.setParameter("region/inclusion/radius", 0.008).ok());
    EXPECT_NEAR(c.fillFraction("inclusion"), kPi * 64e-6 / 4e-4, 1e-12);
    ASSERT_TRUE(c.setParameter("resonator/r1/mass", 0.004).ok());
    EXPECT_EQ(c.parameter("resonator/r1/mass").value(), 0.004);
    // A square cell stays square, and the inclusion and the resonator stay at its centre.
    ASSERT_TRUE(c.setParameter("lattice.a", 0.03).ok());
    EXPECT_NEAR(c.parameter("lattice.b").value(), 0.03, 1e-15);
    EXPECT_TRUE(c.regions[0].shape.centre.isApprox(Vec3(0.015, 0.015, 0.0), 1e-12));
    EXPECT_TRUE(c.resonators[0].position.isApprox(Vec3(0.015, 0.015, 0.0), 1e-12));
    EXPECT_EQ(c.lattice.kind, LatticeKind::Square);
    // A rectangular cell changes one length.
    UnitCell rect = circularInclusionCell(Lattice::rectangular(0.02, 0.03), 0.005, "air", "steel");
    ASSERT_TRUE(rect.setParameter("lattice.b", 0.04).ok());
    EXPECT_NEAR(rect.parameter("lattice.a").value(), 0.02, 1e-15);
    EXPECT_NEAR(rect.regions[0].shape.centre.y(), 0.02, 1e-12);
    // Width and height are full sizes.
    UnitCell bar = squareCell();
    bar.regions[0].shape.kind = ShapeKind::Rectangle;
    ASSERT_TRUE(bar.setParameter("region/inclusion/width", 0.01).ok());
    ASSERT_TRUE(bar.setParameter("region/inclusion/height", 0.004).ok());
    EXPECT_NEAR(bar.regions[0].shape.halfSize.x(), 0.005, 1e-15);
    EXPECT_NEAR(bar.fillFraction("inclusion"), 0.01 * 0.004 / 4e-4, 1e-12);

    EXPECT_FALSE(c.setParameter("region/nothing/radius", 0.001).ok());
    EXPECT_FALSE(c.setParameter("region/inclusion/radius", -0.001).ok());
    EXPECT_FALSE(c.setParameter("lattice.a", 0.0).ok());
    EXPECT_FALSE(c.setParameter("resonator/r1/charge", 1.0).ok());
    EXPECT_FALSE(c.setParameter("region/inclusion/radius", std::nan("")).ok());
    EXPECT_FALSE(c.parameter("colour"));
}

TEST(UnitCell, ValidationFindsWhatCannotBeBuilt)
{
    UnitCell wide = squareCell(0.02, 0.011);
    EXPECT_TRUE(hasCode(wide.validate(), "region.image"));
    EXPECT_FALSE(wide.valid());

    UnitCell thin = squareCell(0.02, 0.0097);
    EXPECT_TRUE(thin.valid());
    thin.manufacturing.minimumWall = 0.001;  // 0.6 mm is left between neighbouring inclusions
    EXPECT_TRUE(hasCode(thin.validate(), "manufacturing.wall"));
    UnitCell small = squareCell(0.02, 0.0002);
    small.manufacturing.minimumFeature = 0.0005;
    EXPECT_TRUE(hasCode(small.validate(), "manufacturing.feature"));
    small.manufacturing.minimumFeature = 0.0003;
    EXPECT_TRUE(small.valid());

    UnitCell c = squareCell();
    c.regions.push_back(c.regions[0]);
    EXPECT_TRUE(hasCode(c.validate(), "region.id"));
    c = squareCell();
    c.regions[0].treatment = "magic";
    EXPECT_TRUE(hasCode(c.validate(), "region.treatment"));
    c = squareCell();
    c.regions[0].shape.radius = 0.0;
    EXPECT_TRUE(hasCode(c.validate(), "region.shape"));
    c = squareCell();
    c.resonators.push_back({"r", "antigravity", Vec3::Zero(), {}});
    EXPECT_TRUE(hasCode(c.validate(), "resonator.kind"));
    c = squareCell();
    c.resonators.push_back({"r", "helmholtz", Vec3::Zero(), {{"cavityVolume", 1e-6}, {"neckArea", 1e-5}}});
    EXPECT_TRUE(hasCode(c.validate(), "resonator.parameter"));  // no neck length
    c = squareCell();
    c.interfaces.push_back({"i", "inclusion", "shell", "continuous", {}, ""});
    EXPECT_TRUE(hasCode(c.validate(), "interface.region"));
    c = squareCell();
    c.interfaces.push_back({"i", "inclusion", "", "glued-by-hope", {}, ""});
    EXPECT_TRUE(hasCode(c.validate(), "interface.condition"));
    c = squareCell();
    c.matrixMaterialId.clear();
    EXPECT_TRUE(hasCode(c.validate(), "matrix.material", "warning"));
    // A slab along a translation the chain does not have.
    UnitCell layers = layeredCell(0.003, 0.001, "water", "steel");
    layers.regions[0].shape.axis = 1;
    EXPECT_TRUE(hasCode(layers.validate(), "region.shape"));
    // A polygon needs a plane.
    UnitCell cube = circularInclusionCell(Lattice::cubic(0.01), 0.003, "air", "steel");
    cube.regions[0].shape.kind = ShapeKind::Polygon;
    cube.regions[0].shape.vertices = {Vec3(0, 0, 0), Vec3(0.001, 0, 0), Vec3(0, 0.001, 0)};
    EXPECT_TRUE(hasCode(cube.validate(), "region.shape"));
}

TEST(UnitCell, RoundTripsThroughJsonWithoutLoss)
{
    UnitCell c = squareCell();
    c.name = "Everything";
    c.orientation = 0.2;
    c.thickness = 0.05;
    c.manufacturing = {0.0004, 0.0008};
    c.regions[0].shape.kind = ShapeKind::Annulus;
    c.regions[0].shape.innerRadius = 0.004;
    c.regions[0].shape.openingAngle = 0.3;
    c.regions[0].shape.openingDirection = 1.1;
    c.regions[0].role = RegionRole::Resonator;
    c.regions[0].treatment = "rigid";
    CellRegion poly;
    poly.id = "wedge";
    poly.role = RegionRole::Wall;
    poly.shape.kind = ShapeKind::Polygon;
    poly.shape.centre = Vec3(0.003, 0.003, 0.0);
    poly.shape.vertices = {Vec3(0, 0, 0), Vec3(0.002, 0, 0), Vec3(0, 0.002, 0)};
    poly.materialId = "steel";
    c.regions.push_back(poly);
    CellRegion ell;
    ell.id = "lens";
    ell.role = RegionRole::Channel;
    ell.shape.kind = ShapeKind::Ellipse;
    ell.shape.centre = Vec3(0.016, 0.004, 0.0);
    ell.shape.halfSize = Vec3(0.002, 0.001, 0.0);
    ell.shape.rotation = 0.4;
    ell.materialId = "water";
    c.regions.push_back(ell);
    c.resonators.push_back({"h", "helmholtz", Vec3(0.01, 0.002, 0.0), {{"cavityVolume", 2e-6}, {"neckArea", 3e-6}, {"neckLength", 0.002}}});
    c.interfaces.push_back({"film", "lens", "", "impedance", {{"impedance", 1.5e6}}, "polymer-film"});
    ASSERT_TRUE(c.valid());
    const auto back = UnitCell::fromJson(c.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), c.toJson());
    EXPECT_NEAR(back.value().regions[1].shape.measure(c.lattice), 2e-6, 1e-18);
    // The same answers at the same points.
    for (double x : {0.001, 0.0045, 0.0105, 0.016, 0.0195})
        for (double y : {0.001, 0.004, 0.0105, 0.0152}) {
            const CellRegion* p = c.regionAt(Vec3(x, y, 0));
            const CellRegion* q = back.value().regionAt(Vec3(x, y, 0));
            EXPECT_EQ(p ? p->id : "", q ? q->id : "");
        }
    EXPECT_FALSE(UnitCell::fromJson(nlohmann::json::array()));
    nlohmann::json bad = c.toJson();
    bad["regions"][0]["shape"]["kind"] = "blob";
    EXPECT_FALSE(UnitCell::fromJson(bad));
    bad = c.toJson();
    bad["regions"][0]["role"] = "decoration";
    EXPECT_FALSE(UnitCell::fromJson(bad));
}

TEST(CellAssembly, FiniteArraysDefectsAndPlacedCells)
{
    const double a = 0.02;
    Assembly s;
    s.id = "array";
    s.cell = squareCell(a, 0.006);
    s.counts = {5, 3, 1};
    s.origin = Vec3(0.1, -0.03, 0.0);
    s.defects.push_back({{2, 1, 0}, DefectKind::Missing, {}, std::nullopt, "a waveguide starts here"});
    s.defects.push_back({{4, 0, 0}, DefectKind::Modified, {{"region/inclusion/radius", 0.003}}, std::nullopt, ""});
    UnitCell other = squareCell(a, 0.004);
    other.regions[0].materialId = "lead";
    s.defects.push_back({{0, 2, 0}, DefectKind::Replaced, {}, other, ""});
    ASSERT_TRUE(s.valid());
    EXPECT_EQ(s.cellCount(), 15u);
    const auto resolved = s.resolve();
    ASSERT_TRUE(resolved) << resolved.message();
    const ResolvedAssembly& r = resolved.value();
    EXPECT_TRUE(r.boundsMin().isApprox(Vec3(0.1, -0.03, 0.0), 1e-12));
    EXPECT_TRUE(r.boundsMax().isApprox(Vec3(0.2, 0.03, 0.0), 1e-12));
    EXPECT_NEAR(r.extent(0), 0.1, 1e-15);
    const auto centre = [&](int i, int j) -> Vec3 { return s.origin + Vec3((i + 0.5) * a, (j + 0.5) * a, 0.0); };

    RegionHit hit = r.at(centre(1, 2));
    ASSERT_TRUE(hit.inside);
    EXPECT_EQ(hit.index, (std::array<int, 3>{1, 2, 0}));
    ASSERT_NE(hit.region, nullptr);
    EXPECT_EQ(hit.materialId(), "steel");
    hit = r.at(centre(1, 2) + Vec3(0.009, 0.009, 0.0));
    EXPECT_TRUE(hit.inside);
    EXPECT_EQ(hit.region, nullptr);
    EXPECT_EQ(hit.materialId(), "air");
    // Outside the finite structure there is no cell: the structure has ends.
    EXPECT_FALSE(r.at(s.origin + Vec3(-0.001, 0.01, 0.0)).inside);
    EXPECT_FALSE(r.at(s.origin + Vec3(0.1001, 0.01, 0.0)).inside);
    EXPECT_FALSE(r.at(s.origin + Vec3(0.05, 0.0601, 0.0)).inside);
    // The missing cell is all matrix; the modified one is smaller; the replaced one is another material.
    hit = r.at(centre(2, 1));
    EXPECT_TRUE(hit.inside);
    EXPECT_EQ(hit.region, nullptr);
    EXPECT_NE(r.at(centre(4, 0)).region, nullptr);
    EXPECT_EQ(r.at(centre(4, 0) + Vec3(0.004, 0.0, 0.0)).region, nullptr);
    EXPECT_NE(r.at(centre(3, 0) + Vec3(0.004, 0.0, 0.0)).region, nullptr);
    EXPECT_EQ(r.at(centre(0, 2)).materialId(), "lead");
    EXPECT_EQ(r.materialIds(), (std::vector<std::string>{"air", "lead", "steel"}));

    // A placed cell lies on top of the arrangement and may stand outside it.
    Assembly withPlaced = s;
    PlacedCell pc;
    pc.cell = squareCell(a, 0.008);
    pc.cell.regions[0].materialId = "rubber";
    pc.origin = Vec3(0.3, 0.0, 0.0);
    withPlaced.placed.push_back(pc);
    const auto rp = withPlaced.resolve();
    ASSERT_TRUE(rp) << rp.message();
    hit = rp.value().at(Vec3(0.31, 0.01, 0.0));
    ASSERT_TRUE(hit.inside);
    EXPECT_EQ(hit.placed, 0);
    EXPECT_EQ(hit.materialId(), "rubber");
    EXPECT_FALSE(rp.value().at(Vec3(0.25, 0.01, 0.0)).inside);
    EXPECT_NEAR(rp.value().boundsMax().x(), 0.32, 1e-12);

    // Refusals and findings.
    Assembly bad = s;
    bad.defects.push_back({{7, 0, 0}, DefectKind::Missing, {}, std::nullopt, ""});
    EXPECT_TRUE(hasCode(bad.validate(), "defect.index"));
    bad = s;
    bad.defects.push_back({{2, 1, 0}, DefectKind::Missing, {}, std::nullopt, ""});
    EXPECT_TRUE(hasCode(bad.validate(), "defect.index"));
    bad = s;
    bad.defects[1].parameters = {{"region/inclusion/radius", 0.02}};
    EXPECT_FALSE(bad.valid());  // the modified inclusion no longer fits its cell
    bad = s;
    bad.defects[2].replacement = circularInclusionCell(Lattice::square(0.03), 0.004, "air", "lead");
    EXPECT_FALSE(bad.resolve());
    bad = s;
    bad.counts = {5, 3, 2};
    EXPECT_FALSE(bad.valid());
    bad = s;
    bad.counts = {0, 3, 1};
    EXPECT_FALSE(bad.valid());
    EXPECT_FALSE(s.cellAt(5, 0, 0));
}

TEST(CellAssembly, GradedParametersAndGradedCellDimensions)
{
    const double a = 0.02;
    Assembly s;
    s.cell = squareCell(a, 0.004);
    s.counts = {9, 4, 1};
    Grading radius;
    radius.parameter = "region/inclusion/radius";
    radius.axis = 0;
    radius.start = 0.002;
    radius.end = 0.008;
    s.gradings.push_back(radius);
    ASSERT_TRUE(s.valid());
    for (int i = 0; i < 9; ++i)
        EXPECT_NEAR(s.cellAt(i, 2).value().parameter("region/inclusion/radius").value(), 0.002 + 0.006 * i / 8.0, 1e-15) << i;
    // Symmetric: from the middle to both edges, as a lens is graded.
    s.gradings[0].symmetric = true;
    s.gradings[0].start = 0.008;
    s.gradings[0].end = 0.002;
    EXPECT_NEAR(s.cellAt(4, 0).value().parameter("region/inclusion/radius").value(), 0.008, 1e-15);
    EXPECT_NEAR(s.cellAt(0, 0).value().parameter("region/inclusion/radius").value(), 0.002, 1e-15);
    EXPECT_NEAR(s.cellAt(8, 0).value().parameter("region/inclusion/radius").value(), 0.002, 1e-15);
    EXPECT_NEAR(s.cellAt(2, 0).value().parameter("region/inclusion/radius").value(), 0.005, 1e-15);
    s.gradings[0].profile = GradingProfile::Power;
    s.gradings[0].exponent = 2.0;
    EXPECT_NEAR(s.cellAt(2, 0).value().parameter("region/inclusion/radius").value(), 0.008 - 0.006 * 0.25, 1e-15);
    // A table gives each column its own value.
    s.gradings[0].profile = GradingProfile::Table;
    s.gradings[0].table = {0.001, 0.002, 0.003, 0.004, 0.005, 0.004, 0.003, 0.002, 0.001};
    ASSERT_TRUE(s.valid());
    EXPECT_NEAR(s.cellAt(4, 3).value().parameter("region/inclusion/radius").value(), 0.005, 1e-15);
    s.gradings[0].table.pop_back();
    EXPECT_FALSE(s.valid());

    // A graded radius that outgrows its cell is found, with the cell named.
    Assembly grown = s;
    grown.gradings[0] = radius;
    grown.gradings[0].end = 0.012;
    const auto issues = grown.validate();
    ASSERT_TRUE(hasCode(issues, "region.image"));
    bool named = false;
    for (const CellIssue& i : issues)
        named = named || i.message.find("cell (") != std::string::npos;
    EXPECT_TRUE(named);

    // Graded periodicity: the cell length varies along its own translation and the cells still tile.
    Assembly chirped;
    chirped.cell = squareCell(a, 0.004);
    chirped.counts = {6, 2, 1};
    Grading length;
    length.parameter = "lattice.a";
    length.axis = 0;
    length.start = 0.02;
    length.end = 0.03;
    chirped.gradings.push_back(length);
    ASSERT_TRUE(chirped.valid());
    const auto rc = chirped.resolve();
    ASSERT_TRUE(rc) << rc.message();
    double sum = 0.0;
    for (int i = 0; i < 6; ++i) {
        EXPECT_NEAR(rc.value().cellOrigin(i, 0).x(), sum, 1e-12) << i;
        const double ai = 0.02 + 0.01 * i / 5.0;
        // Each inclusion sits in the middle of its own, longer cell; the other translation is unchanged.
        const RegionHit hit = rc.value().at(Vec3(sum + 0.5 * ai, 0.01, 0.0));
        ASSERT_TRUE(hit.inside);
        EXPECT_EQ(hit.index[0], i);
        EXPECT_NE(hit.region, nullptr) << i;
        EXPECT_NEAR(hit.cell->parameter("lattice.b").value(), 0.02, 1e-15);
        sum += ai;
    }
    EXPECT_NEAR(rc.value().extent(0), sum, 1e-12);
    EXPECT_NEAR(rc.value().extent(1), 0.04, 1e-12);
    // A length graded across the other translation would leave gaps: refused.
    chirped.gradings[0].axis = 1;
    EXPECT_FALSE(chirped.valid());
    EXPECT_FALSE(chirped.resolve());
    // One cell cannot have another length than its row: refused as a defect.
    Assembly odd;
    odd.cell = squareCell(a, 0.004);
    odd.counts = {3, 3, 1};
    odd.defects.push_back({{1, 1, 0}, DefectKind::Modified, {{"lattice.a", 0.03}}, std::nullopt, ""});
    EXPECT_FALSE(odd.valid());
    // Unknown parameter.
    Assembly unknown = odd;
    unknown.defects.clear();
    Grading g;
    g.parameter = "region/none/radius";
    unknown.gradings.push_back(g);
    EXPECT_TRUE(hasCode(unknown.validate(), "grading.parameter"));

    // One dimension: a chirped layered medium.
    Assembly stack;
    stack.cell = layeredCell(0.003, 0.001, "water", "steel");
    stack.counts = {10, 1, 1};
    Grading period;
    period.parameter = "lattice.a";
    period.start = 0.004;
    period.end = 0.006;
    stack.gradings.push_back(period);
    ASSERT_TRUE(stack.valid());
    const auto rs = stack.resolve();
    ASSERT_TRUE(rs) << rs.message();
    EXPECT_NEAR(rs.value().extent(0), 10 * 0.005, 1e-12);
    // The last cell is 6 mm long; its steel layer is its last quarter.
    const double lastStart = rs.value().cellOrigin(9).x();
    EXPECT_EQ(rs.value().at(Vec3(lastStart + 0.004, 0, 0)).materialId(), "water");
    EXPECT_EQ(rs.value().at(Vec3(lastStart + 0.005, 0, 0)).materialId(), "steel");
}

TEST(CellAssembly, ParametersAndJson)
{
    Assembly s;
    s.id = "lens";
    s.name = "Graded array";
    s.cell = squareCell(0.02, 0.004);
    s.counts = {7, 5, 1};
    s.origin = Vec3(0.01, 0.02, 0.0);
    s.periodicity = Periodicity::Finite;
    Grading g;
    g.parameter = "region/inclusion/radius";
    g.axis = 1;
    g.profile = GradingProfile::Power;
    g.start = 0.007;
    g.end = 0.002;
    g.exponent = 2.0;
    g.symmetric = true;
    s.gradings.push_back(g);
    s.defects.push_back({{3, 2, 0}, DefectKind::Modified, {{"region/inclusion/radius", 0.001}}, std::nullopt, "tuned"});
    UnitCell other = squareCell(0.02, 0.003);
    s.defects.push_back({{0, 0, 0}, DefectKind::Replaced, {}, other, ""});
    PlacedCell pc;
    pc.cell = squareCell(0.02, 0.005);
    pc.origin = Vec3(0.5, 0.5, 0.0);
    s.placed.push_back(pc);
    ASSERT_TRUE(s.valid());

    const std::vector<std::string> keys = s.parameterKeys();
    for (const char* k : {"lattice.a", "region/inclusion/radius", "counts.1", "counts.2", "grading/0/start", "grading/0/end", "grading/0/exponent"})
        EXPECT_TRUE(has(keys, k)) << k;
    EXPECT_FALSE(has(keys, "counts.3"));
    for (const std::string& k : keys)
        EXPECT_TRUE(s.parameter(k)) << k;
    ASSERT_TRUE(s.setParameter("counts.1", 9).ok());
    EXPECT_EQ(s.counts[0], 9);
    EXPECT_FALSE(s.setParameter("counts.1", 2.5).ok());
    EXPECT_FALSE(s.setParameter("counts.1", 0).ok());
    ASSERT_TRUE(s.setParameter("grading/0/end", 0.003).ok());
    EXPECT_EQ(s.gradings[0].end, 0.003);
    EXPECT_FALSE(s.setParameter("grading/4/end", 0.003).ok());
    ASSERT_TRUE(s.setParameter("region/inclusion/radius", 0.0045).ok());
    EXPECT_EQ(s.cell.regions[0].shape.radius, 0.0045);

    const auto back = Assembly::fromJson(s.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), s.toJson());
    ASSERT_TRUE(back.value().valid());
    const auto r1 = s.resolve(), r2 = back.value().resolve();
    ASSERT_TRUE(r1);
    ASSERT_TRUE(r2);
    for (int j = 0; j < 5; ++j)
        for (int i = 0; i < 9; ++i)
            EXPECT_EQ(r1.value().cell(i, j).toJson(), r2.value().cell(i, j).toJson());

    Assembly infinite = s;
    infinite.periodicity = Periodicity::InfiniteApproximation;
    EXPECT_EQ(infinite.toJson()["periodicity"], "infinite-approximation");
    EXPECT_EQ(Assembly::fromJson(infinite.toJson()).value().periodicity, Periodicity::InfiniteApproximation);
    nlohmann::json bad = s.toJson();
    bad["periodicity"] = "sometimes";
    EXPECT_FALSE(Assembly::fromJson(bad));
    bad = s.toJson();
    bad["gradings"][0]["profile"] = "wiggly";
    EXPECT_FALSE(Assembly::fromJson(bad));
    bad = s.toJson();
    bad["defects"][0].erase("index");
    EXPECT_FALSE(Assembly::fromJson(bad));
    EXPECT_FALSE(Assembly::fromJson(nlohmann::json::object()));
}
