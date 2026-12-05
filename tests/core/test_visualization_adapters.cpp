// The physics results as visualization datasets (REQ-CHAT-20261128-012, RES-VIS-006, RES-VIS-012,
// ADR-000248): each adapter wraps the solver's memory (pointer identity), states what the result
// is (units that parse, frames, time, sampling, provenance, uncertainty by source), and the data
// read through the model agree with independent values - the closed-form monopole field
// (|p| = A / r, phase -k r under e^{+j omega t}), the electromagnetic module's own |E|, the
// layered solver's own von Mises stresses, the molecular-dynamics run's own kinetic energy.
#include "MatterFixture.h"

#include "acoustics/FieldGrid.h"
#include "atomistic/Crystal.h"
#include "atomistic/ForceField.h"
#include "atomistic/MolecularDynamics.h"
#include "coupling/MatterVisualization.h"
#include "coupling/VisualizationAdapters.h"
#include "electromagnetics/EmStudy.h"
#include "experiments/MeasurementRecord.h"
#include "fdtd/FdtdSetup.h"
#include "mechanics/LayeredSolid.h"
#include "visualization/DatasetJson.h"
#include "visualization/DerivedQuantities.h"
#include "visualization/FieldSampling.h"
#include "visualization/Isosurfaces.h"
#include "visualization/VisualizationScene.h"

#include <gtest/gtest.h>

#include <cmath>
#include <map>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

constexpr double kPiValue = 3.14159265358979323846;

void expectDescribed(const vis::Metadata& m)
{
    EXPECT_TRUE(vis::unitIsValid(m.quantity.unit)) << m.quantity.unit;
    EXPECT_TRUE(m.undeclaredFacts().empty());
    EXPECT_FALSE(m.frame.empty());
    EXPECT_TRUE(m.validate()) << m.validate().message();
}

mechanics::BodyLayer steelLayer(double thickness, int through)
{
    mechanics::ElasticMaterial m;
    m.name = "steel";
    m.youngsModulus = 200e9;
    m.poissonsRatio = 0.3;
    m.density = 7850;
    mechanics::BodyLayer l;
    l.name = "steel";
    l.material.base = m;
    l.thickness.start = thickness;
    l.elementsThrough = through;
    return l;
}

}  // namespace

TEST(VisualizationAdapters, TheAcousticFieldIsWrappedAndMatchesTheMonopoleClosedForm)
{
    const double f = 34000.0, c = 340.0, k = 2.0 * kPiValue * f / c;
    acoustics::Medium medium;
    medium.soundSpeed = c;
    medium.density = 1.2;
    acoustics::PointSource source;
    source.position = Vec3::Zero();
    source.frequencyHz = f;
    source.amplitude = Complex(2.0, 0.0);
    source.radius = 0.004;
    const acoustics::FieldEvaluator evaluator({source}, f, medium, std::make_shared<acoustics::FreeFieldModel>());
    acoustics::GridFrame frame;
    frame.origin = Vec3(-0.05, -0.05, 0.0);
    frame.axisU = Vec3(0.1, 0, 0);
    frame.axisV = Vec3(0, 0.1, 0);
    frame.nu = frame.nv = 21;
    const auto result = acoustics::computeField("monopole", evaluator, frame);
    ASSERT_TRUE(result);
    auto d = coupling::acousticFieldDataset(result);
    ASSERT_TRUE(d) << d.message();
    const vis::FieldDataset& p = d.value();
    expectDescribed(p.metadata);
    EXPECT_TRUE(p.frames[0].components[0].aliases(result->pressure.data()));
    EXPECT_FALSE(p.frames[0].components[0].copied());
    EXPECT_EQ(p.metadata.time.kind, vis::TimeKind::Harmonic);
    EXPECT_EQ(p.metadata.time.frequencyHz, f);
    EXPECT_EQ(p.metadata.sourceSolver, "acoustic.freefield.analytical");
    // The centre sample is inside the source's limit: masked, with the reason.
    const std::size_t centre = result->frame.index(10, 10, 0);
    EXPECT_FALSE(p.valid(centre));
    EXPECT_NE(p.mask->reason.find("near-field"), std::string::npos);
    // |p| = A / r and arg p = -k r (e^{+j omega t}: an outgoing wave e^{-jkr}) at every valid sample.
    auto magnitude = vis::magnitude(p);
    auto phase = vis::phase(p);
    ASSERT_TRUE(magnitude && phase);
    int checked = 0;
    for (std::size_t i = 0; i < p.tupleCount(); ++i) {
        if (!p.valid(i))
            continue;
        const double r = p.geometry->position(i).norm();
        EXPECT_NEAR(magnitude.value().real(0, i), 2.0 / r, 1e-5 * 2.0 / r);
        EXPECT_NEAR(std::remainder(phase.value().real(0, i) + k * r, 2.0 * kPiValue), 0.0, 1e-5);
        ++checked;
    }
    EXPECT_GT(checked, 400);
    // Between samples the value is the linear interpolation of the samples (a display reconstruction, as stated).
    auto between = vis::sampleAt(p, 0, Vec3(0.0225, 0.031, 0.0));
    ASSERT_TRUE(between && between.value().valid) << (between ? between.value().reason : between.message());
    EXPECT_EQ(between.value().weights.size(), 4u);
}

TEST(VisualizationAdapters, FullWaveSnapshotsStatisticsHarmonicAndMaterialsAreWrapped)
{
    auto r = std::make_shared<fdtd::FdtdResult>();
    r->name = "box";
    r->metadata.solverId = "acoustic.fdtd";
    r->plan.frame.origin = Vec3(0.0005, 0.0005, 0.0005);
    r->plan.frame.axisU = Vec3(0.008, 0, 0);
    r->plan.frame.axisV = Vec3(0, 0.006, 0);
    r->plan.frame.axisW = Vec3(0, 0, 0.004);
    r->plan.frame.nu = 9;
    r->plan.frame.nv = 7;
    r->plan.frame.nw = 5;
    r->plan.phaseVelocityError = 0.004;
    r->plan.highestFrequency = 20000;
    r->plan.pointsPerWavelength = 17;
    r->output.backend = "cpu (double precision)";
    // Snapshots every 2nd cell: 5 x 4 x 3 samples.
    r->output.snapshotStride = 2;
    r->output.snapshotCells = {5, 4, 3};
    for (int s = 0; s < 3; ++s) {
        r->output.snapshotTimes.push_back(1e-4 * (s + 1));
        std::vector<float> v(60);
        for (std::size_t i = 0; i < v.size(); ++i)
            v[i] = static_cast<float>(s * 100 + static_cast<int>(i));
        r->output.snapshots.push_back(v);
    }
    const std::size_t cells = 9 * 7 * 5;
    r->output.peakMap.assign(cells, 3.0f);
    r->output.exposure.assign(cells, 1e-3f);
    r->output.harmonic.assign(cells, std::complex<double>(0.5, -0.5));
    r->output.harmonicFrequencyHz = 8000;
    r->output.harmonicStart = 1e-3;
    r->output.harmonicEnd = 2e-3;
    r->materialMap.assign(cells, 0);
    r->materialMap[17] = 1;
    r->materialNames = {"Air", "Steel"};

    auto snapshots = coupling::fdtdSnapshotDataset(r);
    ASSERT_TRUE(snapshots) << snapshots.message();
    expectDescribed(snapshots.value().metadata);
    EXPECT_EQ(snapshots.value().frameCount(), 3u);
    for (std::size_t s = 0; s < 3; ++s) {
        EXPECT_TRUE(snapshots.value().frames[s].components[0].aliases(r->output.snapshots[s].data()));
        EXPECT_DOUBLE_EQ(snapshots.value().frames[s].time, r->output.snapshotTimes[s]);
    }
    EXPECT_EQ(snapshots.value().wrappedViews(), 3u);
    // The strided frame: sample (a, b, c) is cell (2a, 2b, 2c) of the region.
    const auto& g = snapshots.value().geometry->grid;
    EXPECT_EQ(g.nu, 5);
    EXPECT_TRUE(g.point(4, 3, 2).isApprox(r->plan.frame.point(8, 6, 4)));
    EXPECT_EQ(snapshots.value().metadata.time.kind, vis::TimeKind::Series);
    EXPECT_NE(snapshots.value().metadata.resolution.find("every 2nd cell"), std::string::npos);
    // The solver states its dispersion but no amplitude uncertainty: declared, with the numbers.
    EXPECT_TRUE(snapshots.value().metadata.declaredUnknown("uncertainty"));

    auto peak = coupling::fdtdStatisticDataset(r, "peak");
    auto exposure = coupling::fdtdStatisticDataset(r, "exposure");
    ASSERT_TRUE(peak && exposure) << peak.message() << exposure.message();
    EXPECT_TRUE(peak.value().frames[0].components[0].aliases(r->output.peakMap.data()));
    EXPECT_EQ(exposure.value().metadata.quantity.unit, "Pa^2 s");
    EXPECT_EQ(peak.value().metadata.interpolation, vis::Interpolation::Nearest);
    EXPECT_FALSE(coupling::fdtdStatisticDataset(r, "average"));

    auto harmonic = coupling::fdtdHarmonicDataset(r);
    ASSERT_TRUE(harmonic) << harmonic.message();
    EXPECT_TRUE(harmonic.value().frames[0].components[0].aliases(r->output.harmonic.data()));
    EXPECT_EQ(harmonic.value().frames[0].components[0].type(), vis::ScalarType::ComplexFloat64);
    EXPECT_EQ(harmonic.value().metadata.time.frequencyHz, 8000.0);

    auto material = coupling::fdtdMaterialDataset(r);
    ASSERT_TRUE(material) << material.message();
    EXPECT_TRUE(material.value().frames[0].components[0].aliases(r->materialMap.data()));
    EXPECT_EQ(material.value().categories[1], "Steel");
    // Cell-constant materials are never blended: halfway between an air cell and the steel one is air or steel.
    const Vec3 steel = r->plan.frame.point(17 % 9, (17 / 9) % 7, 17 / 63), air = r->plan.frame.point(16 % 9, (16 / 9) % 7, 16 / 63);
    auto s = vis::sampleAt(material.value(), 0, 0.51 * steel + 0.49 * air);
    ASSERT_TRUE(s && s.value().valid);
    EXPECT_EQ(s.value().values[0].real(), 1.0);

    // Nothing recorded, nothing invented.
    auto empty = std::make_shared<fdtd::FdtdResult>(*r);
    empty->output.snapshots.clear();
    empty->output.peakMap.clear();
    empty->output.harmonic.clear();
    EXPECT_FALSE(coupling::fdtdSnapshotDataset(empty));
    EXPECT_FALSE(coupling::fdtdStatisticDataset(empty, "peak"));
    EXPECT_FALSE(coupling::fdtdHarmonicDataset(empty));
}

TEST(VisualizationAdapters, ElectromagneticComponentsAreWrappedAndTheirNormIsTheModulesMagnitude)
{
    auto r = std::make_shared<em::EmFieldResult>();
    r->name = "dipole";
    r->metadata.solverId = "em.analytical";
    r->grid.nu = 4;
    r->grid.nv = 3;
    r->grid.axisU = Vec3(0.3, 0, 0);
    r->grid.axisV = Vec3(0, 0.2, 0);
    r->frequencyHz = 2.4e9;
    const std::size_t n = r->grid.count();
    for (int c = 0; c < 3; ++c) {
        r->e[static_cast<std::size_t>(c)].resize(n);
        r->h[static_cast<std::size_t>(c)].resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            r->e[static_cast<std::size_t>(c)][i] = {static_cast<float>(c + 1) * 0.5f, static_cast<float>(i) * 0.1f};
            r->h[static_cast<std::size_t>(c)][i] = {static_cast<float>(i) * 1e-3f, -1e-3f};
        }
    }
    r->excluded.assign(n, 0);
    r->excluded[5] = 1;
    auto e = coupling::emFieldDataset(r, 'E');
    ASSERT_TRUE(e) << e.message();
    expectDescribed(e.value().metadata);
    for (int c = 0; c < 3; ++c)
        EXPECT_TRUE(e.value().frames[0].components[static_cast<std::size_t>(c)].aliases(r->e[static_cast<std::size_t>(c)].data()));
    EXPECT_EQ(e.value().metadata.quantity.unit, "V/m");
    EXPECT_FALSE(e.value().valid(5));
    auto norm = vis::magnitude(e.value());
    ASSERT_TRUE(norm);
    for (std::size_t i = 0; i < n; ++i)
        EXPECT_NEAR(norm.value().real(0, i), r->component(em::FieldComponent::EMagnitude, i).real(), 1e-5);
    auto h = coupling::emFieldDataset(r, 'H');
    ASSERT_TRUE(h);
    EXPECT_EQ(h.value().metadata.quantity.unit, "A/m");
    r->hasH = false;
    EXPECT_FALSE(coupling::emFieldDataset(r, 'H'));
    EXPECT_FALSE(coupling::emFieldDataset(r, 'B'));
}

TEST(VisualizationAdapters, TheLayeredSolidsDisplacementAndStressAreWrappedAndAgreeWithTheSolver)
{
    mechanics::LayeredBody body;
    body.name = "strip";
    body.surface.kind = mechanics::ReferenceSurface::Kind::Plane;
    body.surface.length = 0.2;
    body.surface.width = 0.02;
    body.layers = {steelLayer(0.004, 1), steelLayer(0.002, 1)};
    mechanics::LayerInterface bond;
    bond.name = "bond";
    bond.mechanical = mechanics::InterfaceMechanics::PerfectBonding;
    bond.thermal = mechanics::InterfaceThermal::Perfect;
    body.interfaces = {bond};
    body.elementsU = 6;
    body.elementsV = 1;
    mechanics::LayeredSupports supports;
    supports.clamped = {mechanics::BodyEdge::U0};
    mechanics::LayeredLoads loads;
    loads.edgeForces = {{mechanics::BodyEdge::U1, Vec3(0, 0, -100.0)}};
    auto solved = mechanics::solveLayeredStatic(body, supports, loads);
    ASSERT_TRUE(solved) << solved.message();
    const auto r = std::make_shared<const mechanics::LayeredStaticResult>(solved.take());

    auto geometry = coupling::layeredGeometry(r, {"core", "skin"});
    ASSERT_TRUE(geometry) << geometry.message();
    EXPECT_EQ(geometry.value()->mesh.points.get(), &r->mesh.structure.nodes);  // the solver's nodes, in place
    EXPECT_EQ(geometry.value()->regions.size(), 2u);
    EXPECT_EQ(geometry.value()->regions[1].label, "skin");
    auto u = coupling::layeredDisplacementDataset(r, geometry.value());
    auto stress = coupling::layeredStressDataset(r, geometry.value());
    ASSERT_TRUE(u && stress) << u.message() << stress.message();
    expectDescribed(u.value().metadata);
    expectDescribed(stress.value().metadata);
    EXPECT_EQ(u.value().geometry.get(), stress.value().geometry.get());  // one geometry for both fields
    EXPECT_TRUE(u.value().frames[0].components[2].aliases(r->displacement.data() + 2));
    EXPECT_TRUE(stress.value().frames[0].components[3].aliases(&r->elements.front().stress(3)));
    EXPECT_EQ(stress.value().association, vis::Association::Cell);
    EXPECT_EQ(stress.value().metadata.interpolation, vis::Interpolation::CellConstant);
    const auto& model = r->mesh.structure;
    for (std::size_t node = 0; node < model.nodes.size(); node += 7)
        EXPECT_EQ(u.value().vector(0, node).real(), model.translation(r->displacement, node));
    // The von Mises equivalent derived from the wrapped tensors is the solver's own.
    auto vm = vis::vonMises(stress.value());
    ASSERT_TRUE(vm);
    for (std::size_t e = 0; e < r->elements.size(); ++e)
        EXPECT_NEAR(vm.value().real(0, e), r->elements[e].vonMises, 1e-9 * std::max(1.0, r->elements[e].vonMises));
    // A probe at an element's centre reads that element's stress, and the nodal displacement at a node.
    const std::size_t e = r->elements.size() / 2;
    auto probe = vis::sampleAt(stress.value(), 0, r->elements[e].centre);
    ASSERT_TRUE(probe && probe.value().valid) << (probe ? probe.value().reason : probe.message());
    EXPECT_EQ(probe.value().cell, e);
    EXPECT_DOUBLE_EQ(probe.value().values[0].real(), r->elements[e].stress(0));
    const std::size_t tipNode = static_cast<std::size_t>(model.elements.back().nodes[6]);
    auto tip = vis::sampleAt(u.value(), 0, model.nodes[tipNode]);
    ASSERT_TRUE(tip && tip.value().valid) << (tip ? tip.value().reason : tip.message());
    EXPECT_NEAR(tip.value().values[2].real(), model.translation(r->displacement, tipNode).z(), 1e-12);
}

TEST(VisualizationAdapters, AMatterViewFieldKeepsItsSamplingAndFeatures)
{
    auto p = matter_test::example("d-graded-metal-ceramic.resonant");
    ASSERT_TRUE(p);
    const auto a = matter_test::architecture(*p, "arch-step");
    const nlohmann::json options{{"mesh", {{"elementsU", 4}, {"elementsV", 2}}}};
    auto density = coupling::buildMatterView(a, "st-fgm", p->materials, "property.density", options);
    ASSERT_TRUE(density) << density.message();
    const auto view = std::make_shared<const coupling::MatterView>(density.take());
    auto d = coupling::matterViewDataset(view);
    ASSERT_TRUE(d) << d.message();
    expectDescribed(d.value().metadata);
    // Per element: one value per surface triangle, constant over it.
    EXPECT_EQ(d.value().association, vis::Association::Cell);
    EXPECT_EQ(d.value().tupleCount(), view->field->triangles.size());
    EXPECT_EQ(d.value().metadata.frame, "stack");
    EXPECT_EQ(d.value().geometry->mesh.points.get(), &view->field->positions);
    EXPECT_EQ(d.value().geometry->regions.size(), view->regions.size());
    std::size_t features = view->interfaces.size() + view->directions.size() + (view->layerBoundaries.empty() ? 0 : 1);
    EXPECT_EQ(d.value().geometry->features.size(), features);
    for (std::size_t t = 0; t < view->field->triangles.size(); t += 5)
        EXPECT_EQ(d.value().real(0, t), view->field->values[view->field->triangles[t][1]]);

    // Per node: the view's own values (no copy), linear between them.
    auto temperature = coupling::buildMatterView(a, "st-fgm", p->materials, "temperature", options);
    ASSERT_TRUE(temperature) << temperature.message();
    const auto tv = std::make_shared<const coupling::MatterView>(temperature.take());
    auto t = coupling::matterViewDataset(tv);
    ASSERT_TRUE(t) << t.message();
    EXPECT_EQ(t.value().association, vis::Association::Point);
    EXPECT_TRUE(t.value().frames[0].components[0].aliases(tv->field->values.data()));
    EXPECT_EQ(t.value().metadata.quantity.unit, "K");
    // A view without a field has nothing to show as a field.
    auto bare = coupling::buildMatterView(a, "st-fgm", p->materials, {}, options);
    ASSERT_TRUE(bare);
    EXPECT_FALSE(coupling::matterViewDataset(std::make_shared<const coupling::MatterView>(bare.take())));
}

TEST(VisualizationAdapters, AMeasurementKeepsItsUncertaintyBySourceAndItsProvenance)
{
    experiments::MeasurementRecord record;
    record.id = "rec-1";
    record.deviceId = "daq";
    record.channelId = "ai0";
    record.kind = experiments::MeasurementKind::Spectrum;
    record.category = experiments::DataCategory::Calibrated;
    record.quantity.quantity = experiments::Quantity::Pressure;
    record.uncertainty.add({experiments::UncertaintySource::SensorCalibration, experiments::UncertaintyType::Calibration, 0.03, 0.0, "normal", 0.0,
                            "microphone calibration"});
    record.uncertainty.add({experiments::UncertaintySource::Model, experiments::UncertaintyType::Model, 0.0, 0.2, "rectangular", 0.0, "plane-wave model"});
    auto data = std::make_shared<experiments::MeasurementData>();
    data->axis = {100, 200, 300, 400};
    data->complex = {{1, 0}, {0.5, 0.5}, {0, 1}, {-1, 0}};
    auto d = coupling::measurementDataset(record, data);
    ASSERT_TRUE(d) << d.message();
    expectDescribed(d.value().metadata);
    EXPECT_EQ(d.value().metadata.provenance, vis::Provenance::Measured);
    ASSERT_EQ(d.value().metadata.uncertainty.size(), 2u);
    EXPECT_EQ(d.value().metadata.uncertainty[0].category, vis::UncertaintyCategory::Measurement);
    EXPECT_EQ(d.value().metadata.uncertainty[1].category, vis::UncertaintyCategory::Model);  // kept apart, never merged
    EXPECT_DOUBLE_EQ(d.value().metadata.uncertainty[0].relative, 0.03);
    EXPECT_TRUE(d.value().frames[0].components[0].aliases(data->complex.data()));
    EXPECT_TRUE(d.value().geometry->axis.values->aliases(data->axis.data()));
    EXPECT_EQ(d.value().metadata.quantity.unit, "Pa");
    // Values only where measured.
    EXPECT_FALSE(vis::sampleAxisAt(d.value(), 0, 250.0).value().valid);
    EXPECT_EQ(vis::sampleAxisAt(d.value(), 0, 300.0).value().values[0], std::complex<double>(0, 1));
    // A simulated device is not a measurement.
    record.simulatedDevice = true;
    EXPECT_EQ(coupling::measurementDataset(record, data).value().metadata.provenance, vis::Provenance::Synthetic);

    // A sweep with the swept quantity and a recorded standard uncertainty per sample.
    experiments::MeasurementRecord sweep;
    sweep.id = "iv";
    sweep.deviceId = "smu";
    sweep.kind = experiments::MeasurementKind::Sweep;
    sweep.quantity.quantity = experiments::Quantity::Current;
    sweep.acquisition["axis"] = {{"quantity", "voltage"}, {"unit", "V"}, {"name", "bias"}};
    sweep.acquisition["auxiliary"] = "standard-uncertainty";
    auto iv = std::make_shared<experiments::MeasurementData>();
    iv->axis = {0.0, 0.1, 0.2};
    iv->real = {0.0, 1e-3, 3e-3};
    iv->auxiliary = {1e-6, 1e-6, 2e-6};
    auto s = coupling::measurementDataset(sweep, iv);
    ASSERT_TRUE(s) << s.message();
    EXPECT_EQ(s.value().geometry->axis.quantity.unit, "V");
    ASSERT_EQ(s.value().metadata.uncertainty.size(), 1u);
    EXPECT_TRUE(s.value().metadata.uncertainty[0].perSample->aliases(iv->auxiliary.data()));
    // A sweep that goes up and down is not one axis.
    iv->axis = {0.0, 0.2, 0.1};
    EXPECT_FALSE(coupling::measurementDataset(sweep, iv));
}

TEST(VisualizationAdapters, AMolecularDynamicsTrajectoryIsRecordedOnRequestAndWrapped)
{
    const atomistic::Crystal solid = atomistic::cubicCrystal("fcc", 1.5496, "LJ").value().supercell(4, 4, 4);
    const atomistic::ForceField& field = *atomistic::findForceField("lj.reduced");
    atomistic::MdSettings s;
    s.temperature = 0.1 / 1.380649e-23;
    s.cutoffSigma = 2.5;
    s.timeStep = 0.004;
    s.steps = 40;
    s.sampleEvery = 10;
    auto plain = atomistic::runNve(solid, field, s);
    s.trajectoryEvery = 10;
    auto recorded = atomistic::runNve(solid, field, s);
    ASSERT_TRUE(plain && recorded) << plain.message() << recorded.message();
    EXPECT_TRUE(plain.value().trajectory.empty());
    // Recording changes nothing of the calculation.
    EXPECT_EQ(plain.value().total, recorded.value().total);
    const auto r = std::make_shared<const atomistic::MdResult>(recorded.take());
    ASSERT_EQ(r->trajectory.size(), 5u);
    auto d = coupling::mdTrajectoryParticles(r, "fcc solid");
    ASSERT_TRUE(d) << d.message();
    expectDescribed(d.value().metadata);
    EXPECT_TRUE(d.value().simulated);
    EXPECT_EQ(d.value().frames.size(), 5u);
    EXPECT_TRUE(d.value().frames[2].position[1].aliases(r->trajectory[2].position.data()->data() + 1));
    const vis::ParticleAttribute* velocity = d.value().attribute("velocity");
    const vis::ParticleAttribute* mass = d.value().attribute("mass");
    ASSERT_TRUE(velocity && mass && d.value().attribute("species"));
    // The kinetic energy from the wrapped velocities and masses is the run's own at the same step (10 steps in).
    double kinetic = 0.0;
    for (std::size_t i = 0; i < d.value().frames[1].count; ++i) {
        double v2 = 0.0;
        for (int k = 0; k < 3; ++k)
            v2 += std::pow(velocity->frames[1][static_cast<std::size_t>(k)].real(i), 2);
        kinetic += 0.5 * mass->frames[0][0].real(i) * v2;
    }
    EXPECT_NEAR(kinetic, r->kinetic[1], 1e-12 * r->kinetic[1]);
    EXPECT_DOUBLE_EQ(d.value().frames[1].time, r->time[1]);
    // A run without a trajectory has no particles to show.
    EXPECT_FALSE(coupling::mdTrajectoryParticles(std::make_shared<const atomistic::MdResult>(plain.take()), "plain"));

    // A structure's atoms with their species; its provenance is the caller's statement.
    auto atoms = coupling::crystalParticles(atomistic::cubicCrystal("fcc", 4e-10, "Ar").value(), vis::Provenance::Synthetic);
    ASSERT_TRUE(atoms) << atoms.message();
    EXPECT_EQ(atoms.value().frames[0].count, 4u);
    EXPECT_EQ(atoms.value().attribute("species")->categories, std::vector<std::string>{"Ar"});
    // The four atoms of the conventional fcc cell are each a / sqrt 2 from the three others.
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t j = i + 1; j < 4; ++j)
            EXPECT_NEAR((atoms.value().position(0, i) - atoms.value().position(0, j)).norm(), 4e-10 / std::sqrt(2.0), 1e-22);
    // The trajectory survives a JSON round trip (it then owns its values).
    auto back = vis::particleDatasetFromJson(vis::toJson(d.value()));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().position(4, 17), d.value().position(4, 17));
}

TEST(VisualizationAdapters, LayeredInterfacesShowTheirStates)
{
    // Two layers joined by a finite-stiffness interface with strengths and a debonded patch.
    mechanics::LayeredBody body;
    body.name = "strip";
    body.surface.kind = mechanics::ReferenceSurface::Kind::Plane;
    body.surface.length = 0.2;
    body.surface.width = 0.02;
    body.layers = {steelLayer(0.004, 1), steelLayer(0.002, 1)};
    mechanics::LayerInterface glue;
    glue.name = "glue";
    glue.mechanical = mechanics::InterfaceMechanics::FiniteStiffness;
    glue.normalStiffness = 1e13;
    glue.shearStiffness = 1e13;
    glue.normalStrength = 20e6;
    glue.shearStrength = 10e6;
    glue.debonded = {{0.6, 1.0, 0.0, 1.0}};
    glue.thermal = mechanics::InterfaceThermal::Perfect;
    body.interfaces = {glue};
    body.elementsU = 6;
    body.elementsV = 1;
    mechanics::LayeredSupports supports;
    supports.clamped = {mechanics::BodyEdge::U0};
    mechanics::LayeredLoads loads;
    loads.edgeForces = {{mechanics::BodyEdge::U1, Vec3(0, 0, -100.0)}};
    auto solved = mechanics::solveLayeredStatic(body, supports, loads);
    ASSERT_TRUE(solved) << solved.message();
    const auto r = std::make_shared<const mechanics::LayeredStaticResult>(solved.take());
    ASSERT_FALSE(r->interfacePoints.empty());

    auto sets = coupling::layeredInterfaceDatasets(r, {"glue"});
    ASSERT_TRUE(sets) << sets.message();
    const std::vector<vis::FieldDataset>& d = sets.value();
    ASSERT_EQ(d.size(), 6u);  // state, normal and shear traction, opening, slip, failure index
    const vis::FieldDataset& state = d[0];
    EXPECT_EQ(state.geometry->regions.front().kind, "interface");
    EXPECT_EQ(state.geometry->regions.front().label, "glue");
    ASSERT_EQ(state.tupleCount(), r->interfacePoints.size());
    bool debonded = false, bonded = false;
    for (std::size_t i = 0; i < state.tupleCount(); ++i) {
        const auto& p = r->interfacePoints[i];
        EXPECT_EQ(state.categories[static_cast<std::size_t>(state.real(0, i))], p.state);
        EXPECT_EQ(state.geometry->position(i), p.position);
        debonded = debonded || p.state == "debonded";
        bonded = bonded || p.state == "bonded";
    }
    EXPECT_TRUE(debonded && bonded);
    // Tractions, opening and slip are the solver's own values, wrapped.
    EXPECT_TRUE(d[1].frames[0].components[0].aliases(&r->interfacePoints.front().normalTraction));
    EXPECT_EQ(d[1].metadata.quantity.unit, "Pa");
    EXPECT_EQ(d[3].metadata.quantity.unit, "m");
    for (std::size_t i = 0; i < state.tupleCount(); i += 5) {
        EXPECT_EQ(d[2].real(0, i), r->interfacePoints[i].shearTraction);
        EXPECT_EQ(d[4].real(0, i), r->interfacePoints[i].slip);
        ASSERT_TRUE(r->interfacePoints[i].failureIndex.has_value());
        EXPECT_EQ(d[5].real(0, i), *r->interfacePoints[i].failureIndex);
    }
    // A perfect bond shares its nodes: its points are bonded and do not open.
    mechanics::LayeredBody bonded2 = body;
    bonded2.interfaces[0].mechanical = mechanics::InterfaceMechanics::PerfectBonding;
    bonded2.interfaces[0].debonded.clear();
    auto plain = mechanics::solveLayeredStatic(bonded2, supports, loads);
    ASSERT_TRUE(plain);
    auto shared = coupling::layeredInterfaceDatasets(std::make_shared<const mechanics::LayeredStaticResult>(plain.take()));
    ASSERT_TRUE(shared) << shared.message();
    for (std::size_t i = 0; i < shared.value()[0].tupleCount(); ++i) {
        EXPECT_EQ(shared.value()[0].categories[static_cast<std::size_t>(shared.value()[0].real(0, i))], "bonded");
        EXPECT_EQ(shared.value()[3].real(0, i), 0.0);
    }
    // The layers of the mesh are regions of the kind "layer".
    auto g = coupling::layeredGeometry(r, {"core", "skin"});
    ASSERT_TRUE(g);
    EXPECT_EQ(g.value()->regions[0].kind, "layer");
}

// REQ-CHAT-20261203-002: an isosurface layer of a full-wave run's three-dimensional peak pressure or
// exposure was accepted by the layer check (what a demonstration step and the dock ask) and then
// refused by the extraction, so the view stayed empty with no message. The check and the extraction
// now ask one rule (isosurfaceSource): for every kind of scalar volume the check accepts exactly what
// the extraction draws, and refuses the rest with the extraction's own reason.
TEST(VisualizationAdapters, TheLayerCheckAcceptsTheIsosurfacesTheExtractionDrawsAndRefusesTheRestForItsReason)
{
    // A full-wave run over a 9^3 region whose every recorded quantity is r^2: a sphere at each level.
    auto run = std::make_shared<fdtd::FdtdResult>();
    run->name = "run";
    run->metadata.solverId = "acoustic.fdtd";
    acoustics::GridFrame& frame = run->plan.frame;
    frame.origin = Vec3(-1, -1, -1);
    frame.axisU = Vec3(2, 0, 0);
    frame.axisV = Vec3(0, 2, 0);
    frame.axisW = Vec3(0, 0, 2);
    frame.nu = frame.nv = frame.nw = 9;
    run->output.backend = "cpu (double precision)";
    std::vector<float> squared(frame.pointCount());
    for (int k = 0; k < 9; ++k)
        for (int j = 0; j < 9; ++j)
            for (int i = 0; i < 9; ++i)
                squared[frame.index(i, j, k)] = static_cast<float>(frame.point(i, j, k).squaredNorm());
    run->output.snapshotStride = 1;
    run->output.snapshotCells = {9, 9, 9};
    run->output.snapshotTimes = {1e-4};
    run->output.snapshots = {squared};
    run->output.peakMap = squared;
    run->output.exposure = squared;

    vis::DatasetRegistry registry;
    const auto add = [&](const std::string& id, Result<vis::FieldDataset> d) {
        ASSERT_TRUE(d) << id << ": " << d.message();
        registry.add(id, std::make_shared<const vis::FieldDataset>(d.take()));
    };
    add("snapshots", coupling::fdtdSnapshotDataset(run));         // linear between the cell centres
    add("peak", coupling::fdtdStatisticDataset(run, "peak"));      // a per-cell statistic: nearest-sample
    add("exposure", coupling::fdtdStatisticDataset(run, "exposure"));
    ASSERT_TRUE(registry.field("snapshots"));
    // The same samples declared otherwise between them: known at the samples only; values per cell.
    const vis::FieldDataset linear = *registry.field("snapshots");
    vis::FieldDataset samplesOnly = linear;
    samplesOnly.metadata.interpolation = vis::Interpolation::None;
    add("samples-only", samplesOnly);
    vis::FieldDataset perCell = linear;
    perCell.association = vis::Association::Cell;
    perCell.metadata.interpolation = vis::Interpolation::CellConstant;
    perCell.frames.resize(1);
    perCell.frames[0].components[0] = vis::ValueView::own(std::vector<double>(512, 0.5));
    add("per-cell", perCell);

    vis::LayerStack stack;
    std::map<std::string, bool> accepted;
    for (const std::string& id : registry.ids()) {
        vis::Layer layer;
        layer.technique = vis::Technique::Isosurface;
        layer.dataset = id;
        layer.levels = {0.25};
        const Status check = stack.check(layer, registry);
        const auto extracted = vis::isosurfaces(*registry.field(id), 0, layer.levels);
        accepted[id] = check.ok();
        ASSERT_EQ(check.ok(), extracted.ok()) << id << ": the check says '" << check.message() << "', the extraction '" << extracted.message() << "'";
        if (!check) {
            EXPECT_EQ(check.message(), extracted.message()) << id;
            EXPECT_EQ(check.message(), vis::isosurfaceSource(*registry.field(id)).message()) << id;
            continue;
        }
        // What is accepted is drawn: the sphere of radius 1/2 (area pi, to the coarse grid's accuracy).
        ASSERT_EQ(extracted.value().surfaces.size(), 1u);
        EXPECT_FALSE(extracted.value().surfaces[0].triangles.empty()) << id;
        EXPECT_NEAR(extracted.value().surfaces[0].area, kPiValue, 0.3 * kPiValue) << id;
    }
    EXPECT_TRUE(accepted.at("snapshots"));
    for (const char* id : {"peak", "exposure", "samples-only", "per-cell"})
        EXPECT_FALSE(accepted.at(id)) << id;
    // The reason names the data and what to do: a peak (nearest-sample) can be shown as a volume, and the
    // volume check, which asks the volume layer's own rule, accepts it; a per-cell dataset is not a volume.
    const std::string peakReason = vis::isosurfaceSource(*registry.field("peak")).message();
    EXPECT_NE(peakReason.find("nearest-sample"), std::string::npos) << peakReason;
    EXPECT_NE(peakReason.find("peak |p|"), std::string::npos) << peakReason;
    EXPECT_NE(peakReason.find("as a volume"), std::string::npos) << peakReason;
    vis::Layer volume;
    volume.technique = vis::Technique::Volume;
    volume.dataset = "peak";
    EXPECT_TRUE(stack.check(volume, registry)) << stack.check(volume, registry).message();
    volume.dataset = "per-cell";
    const Status cellVolume = stack.check(volume, registry);
    ASSERT_FALSE(cellVolume);
    EXPECT_EQ(cellVolume.message(), vis::volumeSource(*registry.field("per-cell")).message());
    EXPECT_NE(cellVolume.message().find("point association"), std::string::npos);
    EXPECT_EQ(vis::isosurfaceSource(*registry.field("per-cell")).message().find("as a volume"), std::string::npos);
}
