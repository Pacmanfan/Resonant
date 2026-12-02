// The Electric Bell in the visualization engine (Prompt 30, Part VII; REQ-CHAT-20261128-068;
// RES-BELL-029, -030): every domain's data comes from the bell's own solvers, in the world frame,
// on one timeline, and can be shown together or alone.

#include "coupling/ElectricBellVisualization.h"
#include "HandBellFixture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
namespace vis = resonant::visualization;

using hand_bell_test::coarseBell;

namespace {

BellVisualizationOptions small()
{
    BellVisualizationOptions o;
    o.gridSamples = 9;
    o.snapshots = 3;
    o.modes = 2;
    o.spatial.elementsAlong = 12;
    o.spatial.elementsAcross = 1;
    o.spatial.elementsThrough = 1;
    o.transientDuration = 0.05;
    o.transientSamples = 100;
    o.loads = {9e3, 36e3, 144e3};
    return o;
}

}  // namespace

TEST(ElectricBellVisualization, EveryDomainIsComputedByTheBellsSolversOnOneTimeline)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const BellVisualizationOptions o = small();
    auto made = bellScene(s, o);
    ASSERT_TRUE(made.ok()) << made.message();
    const BellScene& scene = made.value();
    EXPECT_EQ(scene.domains(), (std::vector<std::string>{"acoustic", "mechanical", "piezoelectric", "electrical", "energy"}));
    std::set<std::string> ids;
    for (const auto& item : scene.items) {
        EXPECT_TRUE(ids.insert(item.id).second) << item.id;
        EXPECT_TRUE(item.dataset.validate().ok()) << item.id << ": " << item.dataset.validate().message();
        EXPECT_EQ(item.dataset.metadata.provenance, vis::Provenance::Computed) << item.id;
        EXPECT_EQ(item.dataset.metadata.frame, "world") << item.id;  // body-frame data was carried into the world
        EXPECT_FALSE(item.presentation.empty()) << item.id;
        if (item.dataset.metadata.time.kind == vis::TimeKind::Harmonic)
            EXPECT_EQ(item.dataset.metadata.time.frequencyHz, s.source.frequency) << item.id;  // one frequency for every phasor
    }
    for (const char* id : {"acoustic.pressure", "acoustic.pressure-in-time", "acoustic.intensity", "mechanical.geometry", "mechanical.displacement",
                           "mechanical.strain", "mechanical.stress", "mechanical.energy-density", "mechanical.mode-1", "mechanical.mode-2",
                           "piezoelectric.potential", "piezoelectric.electric_field", "piezoelectric.electric_displacement", "piezoelectric.polarization",
                           "piezoelectric.charge-density", "electrical.voltage", "electrical.current", "electrical.instantaneous_power",
                           "electrical.average_power", "electrical.stored_energy", "electrical.load-response-power", "energy.work", "energy.useful",
                           "energy.stored", "energy.residual"})
        EXPECT_NE(scene.find(id), nullptr) << id;

    // Acoustic: the dataset holds the field the solver computed.
    const acoustics::GridFrame grid = bellSceneGrid(s, o.gridSamples);
    auto field = bellPressureField(s, 0.0, grid, "check");
    ASSERT_TRUE(field.ok());
    const auto& pressure = scene.find("acoustic.pressure")->dataset;
    const size_t probe = grid.index(4, 4, 4);
    EXPECT_NEAR(std::abs(pressure.value(0, probe) - std::complex<double>(field.value()->pressure[probe])), 0.0, 1e-9);
    EXPECT_EQ(scene.find("acoustic.pressure-in-time")->dataset.frameCount(), 3u);
    EXPECT_EQ(scene.snapshotTimes.size(), 3u);

    // Mechanical and piezoelectric: the values of the spatially resolved solution, rotated into the world.
    auto spatial = solveBellSpatial(s, 0.0, o.spatial);
    ASSERT_TRUE(spatial.ok());
    const BellSpatialResult& r = spatial.value();
    const auto& u = scene.find("mechanical.displacement")->dataset;
    ASSERT_EQ(u.tupleCount(), size_t(r.nodes));
    size_t tip = 0;
    for (size_t n = 0; n < size_t(r.nodes); ++n)
        if (std::abs(r.displacement[Eigen::Index(3 * n + 2)]) > std::abs(r.displacement[Eigen::Index(3 * tip + 2)]))
            tip = n;
    const Eigen::Vector3cd body(r.displacement[Eigen::Index(3 * tip)], r.displacement[Eigen::Index(3 * tip + 1)], r.displacement[Eigen::Index(3 * tip + 2)]);
    const Eigen::Vector3cd world = r.frame.rotation.cast<std::complex<double>>() * body;
    EXPECT_LT((u.vector(0, tip) - world).norm(), 1e-12 * world.norm());
    EXPECT_LT((u.geometry->position(tip) - r.frame.worldPoint(r.mesh.structure.nodes[tip])).norm(), 1e-12);
    const auto& phi = scene.find("piezoelectric.potential")->dataset;
    double largest = 0.0;
    for (size_t n = 0; n < phi.tupleCount(); ++n) {
        EXPECT_EQ(phi.value(0, n), r.potential[n]);
        largest = std::max(largest, std::abs(phi.value(0, n)));
    }
    EXPECT_NEAR(largest, std::abs(r.voltage), 1e-9 * std::abs(r.voltage));  // the outer electrode carries the terminal voltage
    const auto& e = scene.find("piezoelectric.electric_field")->dataset;
    ASSERT_TRUE(e.mask.has_value());
    for (size_t c = 0; c < e.tupleCount(); ++c)
        EXPECT_EQ(e.valid(c), r.fields[c].piezoelectric);
    const auto& stress = scene.find("mechanical.stress")->dataset;
    EXPECT_TRUE(stress.layout.symmetric);
    EXPECT_TRUE(scene.find("mechanical.strain")->dataset.layout.engineeringShear);
    // The mode shapes are shapes: unit tip deflection.
    const auto& mode = scene.find("mechanical.mode-1")->dataset;
    EXPECT_NEAR(std::abs(mode.vector(0, tip).dot(r.frame.rotation.col(2).cast<std::complex<double>>())), 1.0, 1e-9);

    // Electrical and energy: the transient's own numbers on the shared axis; the records close the balance.
    BellTransientOptions to;
    to.duration = o.transientDuration;
    to.samples = o.transientSamples;
    const auto t = solveBellTransient(s, to).value();
    ASSERT_EQ(scene.times.size(), t.samples.size());
    const auto& voltage = scene.find("electrical.voltage")->dataset;
    ASSERT_EQ(voltage.tupleCount(), t.samples.size());
    for (size_t i = 0; i < t.samples.size(); i += 17)
        EXPECT_EQ(voltage.real(0, i), t.samples[i].voltage);
    for (const char* id : {"electrical.voltage", "electrical.current", "energy.work", "energy.stored"})
        EXPECT_EQ(scene.find(id)->dataset.geometry->axis.count, scene.times.size()) << id;
    const size_t last = t.samples.size() - 1;
    auto at = [&](const char* id) { return scene.find(id)->dataset.real(0, last); };
    EXPECT_NEAR(at("energy.work"),
                at("energy.stored") + at("energy.useful") + at("energy.structural_loss") + at("energy.circuit_loss") + at("energy.radiated") + at("energy.residual"),
                1e-12 * at("energy.work"));
    EXPECT_NEAR(at("electrical.average_power") * t.samples.back().time, at("energy.useful"), 1e-12 * at("energy.useful"));
    EXPECT_NEAR(scene.find("electrical.current")->dataset.real(0, last), t.samples.back().voltage / s.circuit.resistance, 1e-15);
    // The load response: the harmonic chain at each load.
    const auto& response = scene.find("electrical.load-response-power")->dataset;
    ASSERT_EQ(response.tupleCount(), 3u);
    EXPECT_NEAR(response.real(0, 1), solveBellHarmonic(s).value().loadPower, 1e-15);

    const auto j = scene.toJson();
    EXPECT_EQ(j["items"].size(), scene.items.size());
    EXPECT_EQ(j["domains"].size(), 5u);
    EXPECT_FALSE(scene.fidelity.empty());
}

// The domains can be shown alone; without the finite-element resonator the scene says what it lacks;
// a rotated system's fields are rotated with it.
TEST(ElectricBellVisualization, DomainsCanBeIsolatedAndTheFrameFollowsTheSystem)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    BellVisualizationOptions o = small();
    o.spatial3d = false;
    o.snapshots = 0;
    auto scene = bellScene(s, o);
    ASSERT_TRUE(scene.ok()) << scene.message();
    EXPECT_EQ(scene.value().domains(), (std::vector<std::string>{"acoustic", "electrical", "energy"}));
    for (const auto* item : scene.value().ofDomain("electrical"))
        EXPECT_EQ(item->domain, "electrical");
    bool said = false;
    for (const auto& a : scene.value().assumptions)
        said = said || a.find("not resolved in space") != std::string::npos;
    EXPECT_TRUE(said);

    // Turned and moved: the resonator's undeformed geometry lands on the system's face.
    s.resonator.axis = Vec3(0, 1, 0);
    s.resonator.normal = Vec3(1, 0, 0);
    s.resonator.position = Vec3(0.1, 0.0, 0.0);
    s.source.position = Vec3(0.6, 0.015, 0.0);
    BellVisualizationOptions turned = small();
    turned.snapshots = 0;
    turned.modes = 0;
    auto moved = bellScene(s, turned);
    ASSERT_TRUE(moved.ok()) << moved.message();
    const auto& g = *moved.value().find("mechanical.geometry")->dataset.geometry;
    double nearest = 1e300;
    for (size_t i = 0; i < g.pointCount(); ++i)
        nearest = std::min(nearest, (g.position(i) - s.resonator.faceCentre()).norm());
    EXPECT_LT(nearest, 1e-9);  // a node at the middle of the exposed face
    for (size_t i = 0; i < g.pointCount(); ++i)
        EXPECT_LE((g.position(i) - s.resonator.position).dot(s.resonator.normal), 1e-12);  // the body lies behind its exposed face
    // A design the finite elements cannot represent is refused with the reason, not drawn from another model.
    ElectricBellSystem rect = ElectricBellSystem::reference();
    rect.circuit.kind = "rectifier-storage";
    rect.circuit.storageCapacitance = 1e-7;
    rect.circuit.resistance = 1e6;
    auto refused = bellScene(rect, small());
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("spatially resolved"), std::string::npos);
}

// The struck hand bell's scene: the bell where it hangs, its ringing (the solver's displacement,
// rotated into the world), its partials, its sound around it at the same instants, and the chain it drives.
TEST(ElectricBellVisualization, TheStruckBellsSceneShowsItsRingingItsSoundAndTheChain)
{
    const HandBell bell = coarseBell();
    HandBellRingingOptions o;
    o.modes = 2;
    o.minimumFrequency = 500.0;
    o.duration = 0.1;
    o.cellSize = 0.008;
    o.resolutionCheck = 0.0;  // one resolution: this test is about the data, not the uncertainty
    acoustics::GridFrame grid;
    grid.origin = Vec3(-0.3, 0.0, 0.02);
    grid.axisU = Vec3(0.4, 0, 0);
    grid.axisW = Vec3(0, 0, 0.3);
    grid.nu = 7;
    grid.nv = 1;
    grid.nw = 7;
    o.field = grid;
    auto ringing = ringHandBell(bell, ElectricBellSystem::reference(), o);
    ASSERT_TRUE(ringing.ok()) << ringing.message();
    HandBellSceneOptions so;
    so.instants = {0.002, 0.004, 0.006};
    auto made = handBellScene(ringing.value(), so);
    ASSERT_TRUE(made.ok()) << made.message();
    const BellScene& scene = made.value();
    for (const char* id : {"bell.geometry", "bell.displacement", "bell.partial-1", "bell.partial-2", "bell.sound", "bell.face_pressure", "bell.listener_pressure",
                           "bell.mouth_pressure", "bell.cavity_pressure",
                           "bell.voltage", "bell.load_power", "bell.face_work", "bell.useful"})
        ASSERT_NE(scene.find(id), nullptr) << id;
    for (const auto& item : scene.items) {
        EXPECT_TRUE(item.dataset.validate().ok()) << item.id << ": " << item.dataset.validate().message();
        EXPECT_EQ(item.dataset.metadata.frame, "world") << item.id;
    }
    // The ringing is the solver's displacement, rotated into the world, at each instant.
    const auto& r = ringing.value();
    const auto& u = scene.find("bell.displacement")->dataset;
    ASSERT_EQ(u.frameCount(), 3u);
    const Eigen::VectorXd at = r.displacementAt(0.004);
    size_t node = 0;
    for (size_t n = 0; n < r.modes.mesh.structure.nodes.size(); ++n)
        if (r.modes.mesh.structure.translation(at, n).norm() > r.modes.mesh.structure.translation(at, node).norm())
            node = n;
    const Eigen::Vector3cd expected = (r.rotation * r.modes.mesh.structure.translation(at, node)).cast<std::complex<double>>();
    EXPECT_LT((u.vector(1, node) - expected).norm(), 1e-12 * expected.norm());
    // The sound around the bell is the sum of its partials at the same instants.
    const auto& p = scene.find("bell.sound")->dataset;
    ASSERT_EQ(p.frameCount(), 3u);
    const std::vector<float> field = r.fieldAt(0.006);
    double largest = 0.0;
    for (size_t i = 0; i < field.size(); ++i) {
        EXPECT_NEAR(p.real(2, i), field[i], 1e-6 * std::abs(field[i]) + 1e-12);
        largest = std::max(largest, double(std::abs(field[i])));
    }
    EXPECT_GT(largest, 0.0);
    // The chain's records: the voltage is the chain's own.
    const auto& v = scene.find("bell.voltage")->dataset;
    ASSERT_EQ(v.tupleCount(), r.chain.samples.size());
    EXPECT_EQ(v.real(0, r.chain.samples.size() / 2), r.chain.samples[r.chain.samples.size() / 2].voltage);
    EXPECT_NE(scene.fidelity.find("bell"), std::string::npos);
}
