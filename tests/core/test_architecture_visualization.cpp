// Microstructure and material visualization (REQ-CHAT-20261128-110, RES-FAM-054): the internal
// architecture of a feature as datasets of the visualization engine - phases, interfaces, grain
// orientation, a representative tiling; the local fields of conduction and electrostatics through
// a laminate against the series and parallel closed forms; the effective tensor and its directional
// values; manufacturing maps of thin walls and unsupported overhangs on voxel models whose answers
// are counted by hand; a comparison with measurements that keeps measured, reconstructed and
// derived values apart; the levels from the component to the local region of the lattice core of
// the multimaterial example, each labelled resolved or homogenized.
#include "LaboratoryFixture.h"
#include "MatterFixture.h"

#include "coupling/ArchitectureVisualization.h"
#include "electromagnetics/EmMaterial.h"
#include "multiscale/Microstructure.h"
#include "thermal/ThermalMaterial.h"
#include "visualization/ColorMap.h"
#include "visualization/DatasetJson.h"
#include "visualization/DerivedQuantities.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
namespace vis = resonant::visualization;
using nlohmann::json;

namespace {

constexpr double kEpsilon0 = 8.8541878128e-12;

// A two-phase laminate along z: phase 0 a quarter of the period, phase 1 the rest.
MicrostructureModel laminate(const std::string& a, const std::string& b)
{
    auto rve = multiscale::generateRve({{"generator", "layered"}, {"voxels", {4, 4, 16}}, {"size", {1e-3, 1e-3, 1e-3}}, {"phases", {a, b}},
                                        {"axis", 2}, {"fractions", {0.25, 0.75}}, {"periods", 1}});
    EXPECT_TRUE(rve) << rve.message();
    MicrostructureModel m;
    m.rve = rve.value();
    m.source = "a laminate made for the test";
    m.phaseMaterials = {a, b};
    return m;
}

// A library material with the conduction and dielectric properties the closed forms use.
void addMaterial(Project& project, const std::string& id, double k, double eps)
{
    Material m(Id(id), id);
    const auto set = [&m](PhysicsDomain domain, const char* key, double v) {
        PropertyValue p;
        p.value = v;
        p.provenance = Provenance::Measured;
        p.source = "a value made for the test";
        EXPECT_TRUE(m.setProperty(domain, key, p).ok()) << key;
    };
    set(PhysicsDomain::Thermal, "thermalConductivity", k);
    set(PhysicsDomain::Thermal, "density", 2000.0);
    set(PhysicsDomain::Thermal, "specificHeat", 900.0);
    set(PhysicsDomain::Electromagnetic, "relativePermittivity", eps);
    set(PhysicsDomain::Electromagnetic, "relativePermeability", 1.0);
    set(PhysicsDomain::Electromagnetic, "conductivity", 0.0);
    set(PhysicsDomain::Electromagnetic, "lossTangent", 0.0);
    ASSERT_TRUE(project.materials.add(m).ok());
}

double conductivity(const Project& p, const std::string& id)
{
    const Material* m = p.materials.find(Id(id));
    EXPECT_NE(m, nullptr) << id;
    auto t = thermal::thermalMaterial(*m);
    EXPECT_TRUE(t) << t.message();
    return t.value().conductivity;
}

double permittivity(const Project& p, const std::string& id)
{
    const Material* m = p.materials.find(Id(id));
    EXPECT_NE(m, nullptr) << id;
    auto e = em::emMaterialOf(*m, 0.0);
    EXPECT_TRUE(e) << e.message();
    return e.value().relativePermittivity;
}

const vis::FieldDataset* named(const std::vector<vis::FieldDataset>& sets, const std::string& suffix)
{
    for (const auto& d : sets)
        if (d.id.size() >= suffix.size() && d.id.compare(d.id.size() - suffix.size(), suffix.size(), suffix) == 0)
            return &d;
    ADD_FAILURE() << "no dataset ending in " << suffix;
    return nullptr;
}

// A voxel model of solid and void, set by a function of the voxel.
MicrostructureModel solidModel(int n, double size, bool periodic, const std::function<bool(int, int, int)>& solid)
{
    MicrostructureModel m;
    m.rve.n = {n, n, n};
    m.rve.size = {size, size, size};
    m.rve.phases = {"void", "solid"};
    m.rve.periodic = periodic;
    m.rve.phase.assign(m.rve.count(), 0);
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i)
                m.rve.phase[m.rve.index(i, j, k)] = solid(i, j, k) ? 1 : 0;
    m.phaseMaterials = {"void", "mat-aluminum"};
    m.source = "a voxel model made for the test";
    return m;
}

size_t countOf(const vis::FieldDataset& d, double value)
{
    size_t n = 0;
    for (size_t t = 0; t < d.tupleCount(); ++t)
        n += d.real(0, t) == value ? 1 : 0;
    return n;
}

}  // namespace

TEST(ArchitectureVisualization, APhaseMapShowsEveryVoxelWithItsRoleAndTheInterfacesBetweenPhases)
{
    const MicrostructureModel m = laminate("mat-copper", "mat-steel");
    auto sets = microstructureDatasets(m, {{"layer", "host"}}, "arch/lam");
    ASSERT_TRUE(sets) << sets.message();
    const vis::FieldDataset* phase = named(sets.value(), "/cell/phase");
    ASSERT_NE(phase, nullptr);
    EXPECT_EQ(phase->tupleCount(), 256u);
    EXPECT_EQ(phase->categories, (std::vector<std::string>{"mat-copper (layer)", "mat-steel (host)"}));
    EXPECT_EQ(phase->metadata.representation, "resolved");
    EXPECT_EQ(phase->metadata.scale, "cell");
    EXPECT_EQ(phase->metadata.interpolation, vis::Interpolation::Nearest);
    // A quarter of the period is the first phase: 4 of the 16 layers of 16 voxels.
    EXPECT_EQ(countOf(*phase, 0.0), 64u);
    EXPECT_EQ(countOf(*phase, 1.0), 192u);
    // The voxel centres: the first at half a voxel, the last half a voxel short of the cell's edge.
    EXPECT_NEAR(phase->geometry->position(0).z(), 0.5e-3 / 16, 1e-15);
    EXPECT_NEAR(phase->geometry->position(255).z(), 1e-3 - 0.5e-3 / 16, 1e-15);
    // Two interfaces per period (one across the periodic face): the layers on each side, 4 x 16 voxels.
    const vis::FieldDataset* interfaces = named(sets.value(), "/cell/interfaces");
    ASSERT_NE(interfaces, nullptr);
    EXPECT_EQ(countOf(*interfaces, 1.0), 64u);

    // The representative architecture: the periodic cell repeated twice along each axis, the same values.
    auto rep = microstructureDatasets(m, {}, "arch/lam", 2);
    ASSERT_TRUE(rep) << rep.message();
    ASSERT_EQ(rep.value().size(), 1u);
    const vis::FieldDataset& r = rep.value().front();
    EXPECT_EQ(r.metadata.scale, "representative");
    EXPECT_EQ(r.tupleCount(), 8u * 256u);
    const vis::StructuredGrid& g = r.geometry->grid;
    for (int k : {0, 5, 17, 31})
        for (int i : {0, 3, 6})
            EXPECT_EQ(r.real(0, g.index(i, 1, k)), phase->real(0, phase->geometry->grid.index(i % 4, 1, k % 16)));
    // A cell that is not periodic is not repeated.
    MicrostructureModel closed = m;
    closed.rve.periodic = false;
    EXPECT_FALSE(microstructureDatasets(closed, {}, "arch/lam", 2));

    // Grains: the unit c-axis of each voxel's grain, and no value where a voxel belongs to none.
    MicrostructureModel grains = m;
    grains.rve.axes = {{0.0, 0.0, 1.0}, {1.0, 0.0, 0.0}};
    grains.rve.grain.assign(grains.rve.count(), -1);
    for (size_t v = 0; v < grains.rve.count(); ++v)
        grains.rve.grain[v] = grains.rve.phase[v] == 0 ? 0 : (v % 2 == 0 ? 1 : -1);
    auto oriented = microstructureDatasets(grains, {}, "arch/lam");
    ASSERT_TRUE(oriented) << oriented.message();
    const vis::FieldDataset* axis = named(oriented.value(), "/cell/orientation");
    ASSERT_NE(axis, nullptr);
    for (size_t v = 0; v < grains.rve.count(); ++v) {
        ASSERT_EQ(axis->valid(v), grains.rve.grain[v] >= 0) << v;
        if (grains.rve.grain[v] == 0)
            EXPECT_NEAR(axis->vector(0, v).real().z(), 1.0, 1e-15);
        else if (grains.rve.grain[v] == 1)
            EXPECT_NEAR(axis->vector(0, v).real().x(), 1.0, 1e-15);
    }
}

TEST(ArchitectureVisualization, LocalFieldsOfALaminateFollowTheSeriesAndParallelClosedForms)
{
    const auto project = Project::createNew("lam");
    addMaterial(*project, "mat-a", 400.0, 6.0);
    addMaterial(*project, "mat-b", 50.0, 3.0);
    const MicrostructureModel m = laminate("mat-a", "mat-b");
    const double k0 = conductivity(*project, "mat-a"), k1 = conductivity(*project, "mat-b");
    EXPECT_EQ(k0, 400.0);
    ASSERT_GT(k0, 2.0 * k1);
    // Across the layers (series): one heat flux through both, q = -G / (f0 / k0 + f1 / k1); each layer's
    // gradient is q's over its conductivity.
    const double G = 1000.0;  // K/m
    auto across = localFieldDatasets(m, *project, {{"solve", "thermal"}, {"gradient", {0.0, 0.0, G}}, {"localBox", 8}}, "arch/lam");
    ASSERT_TRUE(across) << across.message();
    const double q = -G / (0.25 / k0 + 0.75 / k1);
    const vis::FieldDataset* flux = named(across.value().cell, "/cell/heat-flux");
    const vis::FieldDataset* gradient = named(across.value().cell, "/cell/temperature-gradient");
    ASSERT_NE(flux, nullptr);
    ASSERT_NE(gradient, nullptr);
    EXPECT_EQ(flux->metadata.quantity.unit, "W/m^2");
    EXPECT_EQ(flux->metadata.representation, "resolved");
    for (size_t v = 0; v < m.rve.count(); ++v) {
        const double k = m.rve.phase[v] == 0 ? k0 : k1;
        EXPECT_NEAR(flux->vector(0, v).real().z(), q, 1e-6 * std::abs(q)) << v;
        EXPECT_NEAR(flux->vector(0, v).real().x(), 0.0, 1e-6 * std::abs(q));
        EXPECT_NEAR(gradient->vector(0, v).real().z(), -q / k, 1e-6 * std::abs(q / k)) << v;
    }
    // The local region: 4 x 4 x 8 voxels (the cell is only 4 wide), at the "local" scale, the same values.
    EXPECT_EQ(across.value().localCount, (std::array<int, 3>{4, 4, 8}));
    const vis::FieldDataset* local = named(across.value().local, "/local/heat-flux");
    ASSERT_NE(local, nullptr);
    EXPECT_EQ(local->metadata.scale, "local");
    EXPECT_EQ(local->tupleCount(), 128u);
    EXPECT_NEAR(local->vector(0, 0).real().z(), q, 1e-6 * std::abs(q));

    // Along the layers (parallel): the gradient is the applied one everywhere, each layer conducts its own share.
    auto along = localFieldDatasets(m, *project, {{"solve", "thermal"}, {"gradient", {G, 0.0, 0.0}}, {"localBox", 0}}, "arch/lam");
    ASSERT_TRUE(along) << along.message();
    EXPECT_TRUE(along.value().local.empty());
    const vis::FieldDataset* parallel = named(along.value().cell, "/cell/heat-flux");
    ASSERT_NE(parallel, nullptr);
    for (size_t v = 0; v < m.rve.count(); ++v) {
        const double k = m.rve.phase[v] == 0 ? k0 : k1;
        EXPECT_NEAR(parallel->vector(0, v).real().x(), -k * G, 1e-6 * k * G) << v;
    }

    // Electrostatics of two insulators across the layers: one displacement D = eps0 G / (f0 / e0 + f1 / e1)
    // (E = -grad phi), each layer's field D / (eps0 eps_r) and its energy density E D / 2.
    const MicrostructureModel d = laminate("mat-a", "mat-b");
    const double e0 = permittivity(*project, "mat-a"), e1 = permittivity(*project, "mat-b");
    EXPECT_EQ(e0, 6.0);
    auto electric = localFieldDatasets(d, *project, {{"solve", "electrostatic"}, {"gradient", {0.0, 0.0, G}}, {"localBox", 0}}, "arch/die");
    ASSERT_TRUE(electric) << electric.message();
    const double D = -kEpsilon0 * G / (0.25 / e0 + 0.75 / e1);
    const vis::FieldDataset* field = named(electric.value().cell, "/cell/electric-field");
    const vis::FieldDataset* displacement = named(electric.value().cell, "/cell/electric-displacement");
    const vis::FieldDataset* energy = named(electric.value().cell, "/cell/energy-density");
    ASSERT_NE(field, nullptr);
    ASSERT_NE(displacement, nullptr);
    ASSERT_NE(energy, nullptr);
    EXPECT_EQ(energy->metadata.quantity.unit, "J/m^3");
    for (size_t v = 0; v < d.rve.count(); ++v) {
        const double e = d.rve.phase[v] == 0 ? e0 : e1;
        const double E = D / (kEpsilon0 * e);
        EXPECT_NEAR(displacement->vector(0, v).real().z(), D, 1e-6 * std::abs(D)) << v;
        EXPECT_NEAR(field->vector(0, v).real().z(), E, 1e-6 * std::abs(E)) << v;
        EXPECT_NEAR(energy->real(0, v), 0.5 * E * D, 1e-6 * std::abs(0.5 * E * D)) << v;
    }
    EXPECT_FALSE(localFieldDatasets(m, *project, {{"solve", "acoustic"}}, "arch/lam"));
}

TEST(ArchitectureVisualization, AnEffectiveTensorKeepsItsPrincipalAxesAndItsDirectionalValues)
{
    // The laminate's effective conductivity: the mean along the layers, the series value across them.
    const double k0 = 400.0, k1 = 50.0;
    const double along = 0.25 * k0 + 0.75 * k1, across = 1.0 / (0.25 / k0 + 0.75 / k1);
    Eigen::Matrix3d K = Eigen::Matrix3d::Zero();
    K(0, 0) = K(1, 1) = along;
    K(2, 2) = across;
    const vis::QuantityInfo k{"thermal_conductivity", "thermal conductivity", "W/(m K)"};
    auto box = tensorBoxDataset(K, k, Vec3(0, 0, 0), Vec3(0.02, 0.01, 0.004), 3, "architecture", "arch/lam", "component", {"periodic homogenization"});
    ASSERT_TRUE(box) << box.message();
    const vis::FieldDataset& t = box.value();
    EXPECT_EQ(t.tupleCount(), 27u);
    EXPECT_EQ(t.metadata.representation, "homogenized");
    EXPECT_EQ(t.metadata.scale, "component");
    EXPECT_EQ(t.metadata.frame, "architecture");
    EXPECT_EQ(t.metadata.provenance, vis::Provenance::Derived);
    EXPECT_NEAR((t.tensor(0, 13).real() - K).norm(), 0.0, 1e-12);
    auto largest = vis::principalValue(t, 0);
    auto smallest = vis::principalValue(t, 2);
    auto axis = vis::principalDirection(t, 2);
    ASSERT_TRUE(largest && smallest && axis);
    EXPECT_NEAR(largest.value().real(0, 0), along, 1e-9);
    EXPECT_NEAR(smallest.value().real(0, 0), across, 1e-9);
    EXPECT_NEAR(std::abs(axis.value().vector(0, 0).real().z()), 1.0, 1e-12);  // the smallest across the layers
    Eigen::Matrix3d skew = K;
    skew(0, 1) = 3.0;
    EXPECT_FALSE(tensorBoxDataset(skew, k, Vec3(0, 0, 0), Vec3(1, 1, 1), 2, "architecture", "s", "component", {}));

    // The directional map: n^T K n over the sphere, drawn at its value in each direction.
    auto surface = vis::directionalSurface(K, 3);
    ASSERT_TRUE(surface) << surface.message();
    const Vec3 centre(0.01, 0.005, 0.002);
    const double scale = 1e-3 / along;  // 1 mm for the largest value
    auto map = directionalPropertyDataset(surface.value(), k, centre, scale, "architecture", "arch/lam", "homogenized", "component");
    ASSERT_TRUE(map) << map.message();
    const vis::FieldDataset& d = map.value();
    double lo = 1e300, hi = 0.0;
    for (size_t i = 0; i < d.tupleCount(); ++i) {
        const Vec3 r = d.geometry->position(i) - centre;
        const Vec3 n = r.normalized();
        const double expected = along * (n.x() * n.x() + n.y() * n.y()) + across * n.z() * n.z();
        EXPECT_NEAR(d.real(0, i), expected, 1e-9 * along) << i;
        EXPECT_NEAR(r.norm(), scale * expected, 1e-12) << i;
        lo = std::min(lo, d.real(0, i));
        hi = std::max(hi, d.real(0, i));
    }
    EXPECT_NEAR(hi, along, 1e-9);
    EXPECT_NEAR(lo, across, 1e-9);
    // The legend says what each is: homogenized here, resolved for a voxel model.
    const vis::ColorMap* viridis = vis::findColorMap("viridis");
    ASSERT_NE(viridis, nullptr);
    auto scaleOf = vis::resolve(vis::ColorScale{}, d);
    ASSERT_TRUE(scaleOf);
    bool homogenized = false;
    for (const std::string& n : vis::makeLegend(scaleOf.value(), *viridis, d).notes)
        homogenized = homogenized || n.find("homogenized at the component scale") == 0;
    EXPECT_TRUE(homogenized);
    // The labels are part of the dataset's record and are checked.
    auto back = vis::fieldDatasetFromJson(vis::toJson(d));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().metadata.representation, "homogenized");
    EXPECT_EQ(back.value().metadata.scale, "component");
    vis::Metadata bad = d.metadata;
    bad.representation = "averaged";
    EXPECT_FALSE(bad.validate());
    bad = d.metadata;
    bad.scale = "atomic";
    EXPECT_FALSE(bad.validate());
}

TEST(ArchitectureVisualization, ManufacturingMapsFindThinWallsAndUnsupportedOverhangsAndSayWhatTheyCannotAssess)
{
    // Thin walls: a periodic cell of 16 voxels of 0.1 mm with a wall 2 voxels thick and a slab 8 voxels
    // thick, both across the whole cell. With a minimum feature of 0.45 mm the wall is thinner, the slab not.
    const MicrostructureModel walls = solidModel(16, 1.6e-3, true, [](int, int, int k) { return k == 2 || k == 3 || (k >= 6 && k <= 13); });
    matter::Process process;
    process.id = "proc-test";
    process.kind = "metal-additive";
    process.constraints = {{"minFeatureSize", 4.5e-4}, {"minSelfSupportingAngle", std::numbers::pi / 4.0}};
    process.parameters = {{"buildDirection", {0.0, 0.0, 1.0}}};
    const ManufacturingLimits limits = manufacturingLimitsOf(process);
    ASSERT_TRUE(limits.minimumFeature);
    EXPECT_EQ(limits.minimumKey, "minFeatureSize");
    ASSERT_TRUE(limits.buildDirection);
    auto maps = manufacturingDatasets(walls, limits, "arch/walls");
    ASSERT_TRUE(maps) << maps.message();
    const vis::FieldDataset* thin = named(maps.value().datasets, "/cell/thin-features");
    ASSERT_NE(thin, nullptr);
    EXPECT_EQ(countOf(*thin, 2.0), 2u * 256u);  // the wall
    EXPECT_EQ(countOf(*thin, 1.0), 8u * 256u);  // the slab
    EXPECT_EQ(countOf(*thin, 3.0), 0u);
    EXPECT_EQ(maps.value().report["thin"]["status"], "violated");
    EXPECT_EQ(thin->metadata.provenance, vis::Provenance::Derived);
    bool direction = false;
    for (const vis::Feature& f : thin->geometry->features)
        direction = direction || f.kind == vis::FeatureKind::Direction;
    EXPECT_TRUE(direction);

    // Overhangs: a pillar of 4 x 4 voxels standing on the plate carries a plate one voxel thick over the whole
    // (closed) model. At 45 degrees a plate voxel rests on the pillar's top or on a face neighbour of it:
    // 16 + 16 of the plate's 256 voxels; at 30 degrees the four diagonal neighbours too.
    const auto table = [](int i, int j, int k) { return (k < 8 && i >= 6 && i < 10 && j >= 6 && j < 10) || k == 8; };
    const MicrostructureModel shelf = solidModel(16, 1.6e-3, false, table);
    auto at45 = manufacturingDatasets(shelf, limits, "arch/shelf");
    ASSERT_TRUE(at45) << at45.message();
    EXPECT_EQ(at45.value().report["support"]["unsupportedVoxels"].get<size_t>(), 256u - 32u);
    const vis::FieldDataset* support = named(at45.value().datasets, "/cell/unsupported");
    ASSERT_NE(support, nullptr);
    EXPECT_EQ(countOf(*support, 2.0), 224u);
    EXPECT_EQ(countOf(*support, 1.0), 8u * 16u + 32u);  // the pillar and the supported part of the plate
    ManufacturingLimits steep = limits;
    steep.selfSupportingAngle = std::numbers::pi / 6.0;
    auto at30 = manufacturingDatasets(shelf, steep, "arch/shelf");
    ASSERT_TRUE(at30) << at30.message();
    EXPECT_EQ(at30.value().report["support"]["unsupportedVoxels"].get<size_t>(), 256u - 36u);
    // Built upside down the plate lies on the plate and the pillar hangs from it: every pillar voxel is held.
    ManufacturingLimits flipped = limits;
    flipped.buildDirection = std::array<double, 3>{0.0, 0.0, -1.0};
    auto down = manufacturingDatasets(shelf, flipped, "arch/shelf");
    ASSERT_TRUE(down) << down.message();
    EXPECT_EQ(down.value().report["support"]["unsupportedVoxels"].get<size_t>(), 0u);

    // What a process does not state, or a model cannot show, is not assessed, with the reason.
    ManufacturingLimits none;
    none.process = "proc-none";
    auto bare = manufacturingDatasets(walls, none, "arch/walls");
    ASSERT_TRUE(bare) << bare.message();
    EXPECT_TRUE(bare.value().datasets.empty());
    EXPECT_EQ(bare.value().report["thin"]["status"], "not-assessed");
    EXPECT_EQ(bare.value().report["support"]["status"], "not-assessed");
    ManufacturingLimits tiny = limits;
    tiny.minimumFeature = 2.5e-4;  // two and a half voxels
    tiny.buildDirection = std::array<double, 3>{0.6, 0.0, 0.8};
    auto coarse = manufacturingDatasets(walls, tiny, "arch/walls");
    ASSERT_TRUE(coarse) << coarse.message();
    EXPECT_EQ(coarse.value().report["thin"]["status"], "not-assessed");
    EXPECT_NE(coarse.value().report["thin"]["reason"].get<std::string>().find("fewer than four voxels"), std::string::npos);
    EXPECT_EQ(coarse.value().report["support"]["status"], "not-assessed");
    EXPECT_NE(coarse.value().report["support"]["reason"].get<std::string>().find("not along an axis"), std::string::npos);
}

TEST(ArchitectureVisualization, AComparisonKeepsMeasuredPointsMeasuredAndSaysWhatWasReconstructed)
{
    laboratory::FieldComparison c;
    c.positions = {{0.0, 0.0, 0.0}, {0.01, 0.0, 0.0}, {0.02, 0.0, 0.0}};
    c.measured = {10.0, 12.0, 15.0};
    c.predicted = {9.0, 12.5, 14.0};
    c.residual = {1.0, -0.5, 1.0};
    c.frame = "specimen";
    ComparisonInput in;
    in.quantity = {"temperature", "temperature", "K"};
    in.measuredStandard = {0.3, 0.3, 0.6};
    in.predictedStandard = 0.4;
    in.measurementSource = "lab/run-1";
    in.modelSource = "arch/lam";
    auto sets = comparisonDatasets(c, in);
    ASSERT_TRUE(sets) << sets.message();
    ASSERT_EQ(sets.value().size(), 4u);
    const vis::FieldDataset& measured = sets.value()[0];
    const vis::FieldDataset& predicted = sets.value()[1];
    const vis::FieldDataset& residual = sets.value()[2];
    const vis::FieldDataset& uncertainty = sets.value()[3];
    EXPECT_EQ(measured.metadata.provenance, vis::Provenance::Measured);
    EXPECT_EQ(measured.metadata.interpolation, vis::Interpolation::None);
    EXPECT_EQ(predicted.metadata.provenance, vis::Provenance::Computed);
    EXPECT_EQ(residual.metadata.provenance, vis::Provenance::Derived);
    // One geometry: a probe or a selection reads the same point in each.
    EXPECT_EQ(measured.geometry.get(), residual.geometry.get());
    EXPECT_EQ(measured.geometry.get(), uncertainty.geometry.get());
    EXPECT_EQ(measured.metadata.frame, "specimen");
    for (size_t i = 0; i < 3; ++i) {
        EXPECT_NEAR(residual.real(0, i), measured.real(0, i) - predicted.real(0, i), 1e-12);
        EXPECT_NEAR(uncertainty.real(0, i), std::hypot(in.measuredStandard[i], 0.4), 1e-12);
    }
    EXPECT_NEAR(uncertainty.real(0, 0), 0.5, 1e-12);  // 0.3 and 0.4: a 3-4-5 triangle

    // A reconstructed measurement (a full field from a few gauges) is never shown as measured.
    in.reconstruction = "interpolated between four strain gauges";
    auto rec = comparisonDatasets(c, in);
    ASSERT_TRUE(rec) << rec.message();
    const vis::FieldDataset& r = rec.value()[0];
    EXPECT_EQ(r.metadata.provenance, vis::Provenance::Derived);
    bool said = false;
    for (const std::string& a : r.metadata.assumptions)
        said = said || a.find("reconstructed, not measured directly") == 0;
    EXPECT_TRUE(said);
    in.measuredStandard = {0.3};
    EXPECT_FALSE(comparisonDatasets(c, in));
}

TEST(ArchitectureVisualization, TheLatticeCoreIsShownFromTheComponentToTheLocalRegionEachLevelLabelled)
{
    auto project = matter_test::example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    matter::Architecture a = matter_test::architecture(*project, "arch-multi");
    matter::Feature lattice;
    lattice.id = "core-lattice";
    lattice.kind = "lattice";
    lattice.region = "core";
    lattice.materialId = "mat-fam-al6061";
    lattice.shape = "strut-network";
    lattice.family = "cubic";
    lattice.dimensions["cellSize"] = matter::SourcedValue{4e-3, "m", "assumed"};
    lattice.dimensions["strutDiameter"] = matter::SourcedValue{8e-4, "m", "assumed"};
    lattice.distribution = "periodic";
    a.features.push_back(lattice);
    const json options{{"feature", "core-lattice"}, {"voxels", 20}, {"repeat", 2}, {"solve", "thermal"}, {"voidConductivity", 0.026}, {"localBox", 6}};
    auto view = architectureView(a, *project, options);
    ASSERT_TRUE(view) << view.message();
    const ArchitectureView& v = view.value();
    for (const char* id : {"arch-multi/core-lattice/cell/phase", "arch-multi/core-lattice/cell/interfaces", "arch-multi/core-lattice/representative/phase",
                           "arch-multi/core-lattice/cell/heat-flux", "arch-multi/core-lattice/local/heat-flux",
                           "arch-multi/core-lattice/component/thermal_conductivity", "arch-multi/core-lattice/component/thermal_conductivity-directional"})
        EXPECT_NE(v.find(id), nullptr) << id;
    // Each level is labelled; only the component is homogenized.
    const json& levels = v.navigation["levels"];
    ASSERT_EQ(levels.size(), 4u);
    EXPECT_EQ(levels[0]["scale"], "component");
    EXPECT_EQ(levels[1]["scale"], "representative");
    EXPECT_EQ(levels[2]["scale"], "cell");
    EXPECT_EQ(levels[3]["scale"], "local");
    for (const auto& d : v.datasets)
        EXPECT_EQ(d.dataset->metadata.representation, d.dataset->metadata.scale == "component" ? "homogenized" : "resolved") << d.id;
    // The phase map names the lattice and the pores.
    const vis::FieldDataset* phase = v.find("arch-multi/core-lattice/cell/phase");
    bool lattice_named = false, void_named = false;
    for (const std::string& c : phase->categories) {
        lattice_named = lattice_named || c.find("(lattice)") != std::string::npos;
        void_named = void_named || c.find("(void)") != std::string::npos;
    }
    EXPECT_TRUE(lattice_named && void_named);
    // How the cell contributes: the cubic lattice conducts alike along its three axes, and the component holds that tensor.
    const json& t = v.navigation["contribution"]["tensor"];
    const double kxx = t[0][0].get<double>();
    EXPECT_GT(kxx, 0.0);
    EXPECT_NEAR(t[1][1].get<double>(), kxx, 1e-6 * kxx);
    EXPECT_NEAR(t[2][2].get<double>(), kxx, 1e-6 * kxx);
    const vis::FieldDataset* component = v.find("arch-multi/core-lattice/component/thermal_conductivity");
    EXPECT_NEAR(component->tensor(0, 0).real()(0, 0), kxx, 1e-12 * kxx);
    // The cell's mean heat flux under the applied gradient is minus the effective tensor times it (the same
    // periodic problem, read once as local fields and once as an effective property).
    const vis::FieldDataset* flux = v.find("arch-multi/core-lattice/cell/heat-flux");
    Eigen::Vector3d mean = Eigen::Vector3d::Zero();
    for (size_t i = 0; i < flux->tupleCount(); ++i)
        mean += flux->vector(0, i).real();
    mean /= static_cast<double>(flux->tupleCount());
    EXPECT_NEAR(mean.x(), -kxx * 1.0, 1e-4 * kxx);
    // The host region's process states 0.3 mm as its minimum feature: three voxels of 0.2 mm cannot show it.
    EXPECT_EQ(v.manufacturing["thin"]["status"], "not-assessed");
    EXPECT_EQ(v.manufacturing["support"]["status"], "not-assessed");
    // The summary lists every dataset with its labels.
    const json rows = v.summary();
    EXPECT_EQ(rows.size(), v.datasets.size());
    EXPECT_FALSE(architectureView(a, *project, {{"voxels", 20}}));
    EXPECT_FALSE(architectureView(a, *project, {{"feature", "none"}}));
}

TEST(ArchitectureVisualization, TheServiceListsTheDatasetsAndHandsThemOutOnRequest)
{
    laboratory_test::Fixture f("f-multimaterial-structure.resonant", "matter");
    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    doc["features"] = json::array({{{"id", "core-lattice"},
                                    {"kind", "lattice"},
                                    {"region", "core"},
                                    {"materialId", "mat-fam-al6061"},
                                    {"shape", "strut-network"},
                                    {"family", "cubic"},
                                    {"dimensions",
                                     {{"cellSize", {{"value", 4e-3}, {"unit", "m"}, {"provenance", "assumed"}}},
                                      {"strutDiameter", {{"value", 8e-4}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                    {"distribution", "periodic"}}});
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto listed = f.s.matter.evaluate(f.local(), "arch-multi", "visualization", {{"feature", "core-lattice"}, {"voxels", 12}, {"repeat", 1}});
    ASSERT_TRUE(listed) << listed.error().message;
    const json& rows = listed.value()["datasets"];
    ASSERT_EQ(rows.size(), 2u);  // the phases and the interfaces of the cell
    EXPECT_EQ(rows[0]["representation"], "resolved");
    EXPECT_EQ(rows[0]["scale"], "cell");
    EXPECT_FALSE(listed.value().contains("data"));
    EXPECT_EQ(listed.value()["manufacturing"]["thin"]["status"], "not-assessed");
    auto full = f.s.matter.evaluate(f.local(), "arch-multi", "visualization", {{"feature", "core-lattice"}, {"voxels", 12}, {"repeat", 1}, {"datasets", true}});
    ASSERT_TRUE(full) << full.error().message;
    ASSERT_EQ(full.value()["data"].size(), 2u);
    auto back = visualization::fieldDatasetFromJson(full.value()["data"][0]["dataset"]);
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().tupleCount(), 12u * 12u * 12u);
    EXPECT_EQ(back.value().metadata.representation, "resolved");
    // Nothing was changed.
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-multi", "visualization", {{"voxels", 12}}));

    // A stack's 3D view (RES-FAM-025) with one of its fields as a dataset of the engine as well.
    laboratory_test::Fixture g("b-energy-converter.resonant", "matter");
    const json bonded = g.s.matter.architecture(g.local(), "arch-bonded").value();
    ASSERT_FALSE(bonded["stacks"].empty());
    const std::string stack = bonded["stacks"][0]["id"].get<std::string>();
    auto view = g.s.matter.evaluate(g.local(), "arch-bonded", "visualization", {{"stack", stack}, {"field", "property.density"}, {"datasets", true}});
    // A view without a field is geometry, not a dataset: refused with the reason.
    EXPECT_FALSE(g.s.matter.evaluate(g.local(), "arch-bonded", "visualization", {{"stack", stack}}));
    ASSERT_TRUE(view) << view.error().message;
    ASSERT_EQ(view.value()["datasets"].size(), 1u);
    EXPECT_EQ(view.value()["datasets"][0]["id"], "arch-bonded/" + stack + "/view");
    EXPECT_TRUE(visualization::fieldDatasetFromJson(view.value()["data"][0]["dataset"]));
}
