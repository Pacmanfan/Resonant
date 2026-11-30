// Structural and material visualization (REQ-CHAT-20261128-021, RES-VIS-047..051, ADR-000264):
// the outer surface of solid meshes (a cube of hexahedra has 6 n^2 faces, a 20-node block 6 x 6
// triangles per outer face; inner faces never appear), fields carried onto it without changing a
// value, deformation with the exaggeration stated and the true largest displacement, modal and
// harmonic displacements at a phase, and region maps.
#include "visualization/DatasetJson.h"
#include "visualization/ParticleDataset.h"
#include "visualization/Structures.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

Metadata metadata(const std::string& id, const std::string& unit, Interpolation interpolation)
{
    Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.5;
    m.computedPrecision = "double";
    m.provenance = Provenance::Synthetic;
    m.interpolation = interpolation;
    m.declareUnknown("uncertainty", "constructed");
    return m;
}

// An n x n x n block of 8-node hexahedra over [0, 1]^3, regions by layer in z.
std::shared_ptr<const Geometry> block(int n)
{
    auto points = std::make_shared<std::vector<Vec3>>();
    for (int k = 0; k <= n; ++k)
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i)
                points->push_back(Vec3(i, j, k) / n);
    CellMesh m;
    m.points = points;
    const auto id = [&](int i, int j, int k) { return static_cast<std::uint32_t>(i + (n + 1) * (j + (n + 1) * k)); };
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                m.addCell(CellType::Hexa, {id(i, j, k), id(i + 1, j, k), id(i + 1, j + 1, k), id(i, j + 1, k), id(i, j, k + 1), id(i + 1, j, k + 1),
                                           id(i + 1, j + 1, k + 1), id(i, j + 1, k + 1)});
                m.cellRegion.push_back(k < n / 2 ? 0 : 1);
            }
    Geometry g = Geometry::ofMesh(m);
    g.regions = {{"substrate", "substrate", "steel", "layer"}, {"coating", "coating", "alumina", "coating"}};
    return std::make_shared<const Geometry>(g);
}

}  // namespace

TEST(VisualizationStructures, TheOuterSurfaceHasOnlyTheOuterFacesAndCarriesFieldsUnchanged)
{
    const auto g = block(4);
    auto s = outerSurface(*g);
    ASSERT_TRUE(s) << s.message();
    EXPECT_EQ(s.value().faces, 6u * 16u);
    EXPECT_EQ(s.value().geometry->cellCount(), 2u * 6u * 16u);
    EXPECT_EQ(s.value().geometry->mesh.points.get(), g->mesh.points.get());  // the same points
    // Every surface triangle lies on the cube's boundary, and points outwards.
    for (std::size_t t = 0; t < s.value().geometry->cellCount(); ++t) {
        const auto& m = s.value().geometry->mesh;
        const Vec3 a = (*m.points)[m.node(t, 0)], b = (*m.points)[m.node(t, 1)], c = (*m.points)[m.node(t, 2)];
        const Vec3 centre = (a + b + c) / 3.0;
        EXPECT_NEAR((centre - Vec3(0.5, 0.5, 0.5)).cwiseAbs().maxCoeff(), 0.5, 1e-12);
        EXPECT_GT((b - a).cross(c - a).dot(centre - Vec3(0.5, 0.5, 0.5)), 0.0);
    }
    // A point field and a cell field on the solid, carried onto the surface.
    FieldDataset temperature;
    temperature.name = "temperature";
    temperature.metadata = metadata("temperature", "K", Interpolation::Linear);
    temperature.geometry = g;
    std::vector<double> t;
    for (std::size_t i = 0; i < g->pointCount(); ++i)
        t.push_back(300.0 + g->position(i).z());
    temperature.frames.push_back({0.0, {ValueView::own(t)}});
    auto onT = onSurface(temperature, s.value());
    ASSERT_TRUE(onT) << onT.message();
    EXPECT_TRUE(onT.value().frames[0].components[0].aliases(temperature.frames[0].components[0].data()));
    FieldDataset stress;
    stress.name = "von Mises";
    stress.metadata = metadata("stress.von_mises", "Pa", Interpolation::CellConstant);
    stress.geometry = g;
    stress.association = Association::Cell;
    std::vector<double> sv;
    for (std::size_t c = 0; c < g->cellCount(); ++c)
        sv.push_back(static_cast<double>(c));
    stress.frames.push_back({0.0, {ValueView::own(sv)}});
    auto onS = onSurface(stress, s.value());
    ASSERT_TRUE(onS) << onS.message();
    for (std::size_t tr = 0; tr < onS.value().tupleCount(); ++tr)
        EXPECT_EQ(onS.value().real(0, tr), static_cast<double>(s.value().cellOfTriangle[tr]));
    // Regions follow: the coating's surface is the upper half.
    auto regions = regionMap(s.value().geometry, "block");
    ASSERT_TRUE(regions) << regions.message();
    EXPECT_EQ(regions.value().categories, (std::vector<std::string>{"substrate", "coating"}));
}

TEST(VisualizationStructures, DeformationStatesItsExaggerationAndTheTrueDisplacement)
{
    const auto g = block(2);
    FieldDataset u;
    u.name = "displacement";
    u.metadata = metadata("displacement", "mm", Interpolation::Linear);
    u.geometry = g;
    u.layout = ComponentLayout::vector();
    std::vector<double> x, y, z;
    for (std::size_t i = 0; i < g->pointCount(); ++i) {
        const Vec3 p = g->position(i);
        x.push_back(0.0);
        y.push_back(0.0);
        z.push_back(-0.02 * p.x() * p.x());  // a bending-like 0.02 mm tip deflection
    }
    u.frames.push_back({0.0, {ValueView::own(x), ValueView::own(y), ValueView::own(z)}});
    auto d = deformed(*g, u, 0, 1000.0);
    ASSERT_TRUE(d) << d.message();
    EXPECT_TRUE(d.value().second.exaggerated);
    EXPECT_NEAR(d.value().second.largest, 0.02e-3, 1e-15);  // mm converted to m
    EXPECT_NE(d.value().second.statement.find("exaggerated"), std::string::npos);
    EXPECT_NE(d.value().second.statement.find("2e-05 m"), std::string::npos);
    // The tip moved by 1000 x 0.02 mm = 20 mm; the reference is unchanged.
    const std::size_t tip = 2;  // (1, 0, 0)
    EXPECT_NEAR(d.value().first.position(tip).z(), -0.02, 1e-12);
    EXPECT_NEAR(g->position(tip).z(), 0.0, 1e-15);
    // A harmonic displacement at a phase: Re{U e^{j phase}}.
    FieldDataset h = u;
    h.complex = true;
    h.metadata.time = {TimeKind::Harmonic, 50.0, "e^{+j omega t}", "peak", "", ""};
    std::vector<std::complex<double>> hz;
    for (double v : z)
        hz.push_back({0.0, v});  // 90 degrees ahead
    h.frames = {{0.0, {ValueView::own(std::vector<std::complex<double>>(x.size())), ValueView::own(std::vector<std::complex<double>>(x.size())), ValueView::own(hz)}}};
    auto hd = deformed(*g, h, 0, 1.0, 1.5707963267948966);
    ASSERT_TRUE(hd) << hd.message();
    EXPECT_NEAR(hd.value().first.position(tip).z(), 0.02e-3, 1e-12);  // Re{j (-0.02 mm) j} = +0.02 mm
    EXPECT_FALSE(hd.value().second.exaggerated);
    // A displacement that is not a length is refused.
    FieldDataset wrong = u;
    wrong.metadata.quantity.unit = "Pa";
    EXPECT_FALSE(deformed(*g, wrong, 0, 1.0));
    // The automatic scale makes the largest displacement 5 % of the extent (sqrt 3 m).
    EXPECT_NEAR(automaticDeformationScale(*g, u, 0) * 0.02, 0.05 * std::sqrt(3.0), 1e-9);  // in the dataset's unit (mm)
}

TEST(VisualizationStructures, RegionKindsAndRepresentationsAreStated)
{
    // Regions say what they are; an unknown kind is refused, and the kind survives JSON.
    auto g = block(2);
    EXPECT_TRUE(g->validate());
    EXPECT_EQ(g->regions[1].kind, "coating");
    Geometry odd = *g;
    odd.regions[0].kind = "blob";
    EXPECT_FALSE(odd.validate());
    for (const char* kind : {"grain", "inclusion", "pore", "phase", "interface", "domain", ""}) {
        odd.regions[0].kind = kind;
        EXPECT_TRUE(odd.validate()) << kind;
    }
    auto regions = regionMap(g, "block");
    ASSERT_TRUE(regions) << regions.message();
    auto back = fieldDatasetFromJson(toJson(regions.value()));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().geometry->regions[1].kind, "coating");
    // A particle population says what a particle stands for: atoms are simulated, tracers are not.
    ParticleDataset atoms;
    atoms.name = "atoms";
    atoms.metadata = metadata("position", "m", Interpolation::None);
    atoms.simulated = true;
    atoms.representation = "atom";
    atoms.frames.push_back({0.0, 1, {ValueView::own(std::vector<double>{0.0}), ValueView::own(std::vector<double>{0.0}), ValueView::own(std::vector<double>{0.0})}});
    EXPECT_TRUE(atoms.validate()) << atoms.validate().message();
    auto again = particleDatasetFromJson(toJson(atoms));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().representation, "atom");
    ParticleDataset wrong = atoms;
    wrong.representation = "tracer";  // a simulated population is not made of tracers
    EXPECT_FALSE(wrong.validate());
    wrong.simulated = false;
    wrong.tracedField = "velocity";
    EXPECT_TRUE(wrong.validate()) << wrong.validate().message();
    wrong.representation = "atom";  // tracers are not atoms
    EXPECT_FALSE(wrong.validate());
    wrong.representation = "quark";
    EXPECT_FALSE(wrong.validate());
}
