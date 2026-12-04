// EFM-1, the energy-focusing metamaterial of Demonstration J (REQ-CHAT-20261128-049, RES-META-032, RES-META-033):
// the power through a box from the conserved discrete intensity, checked on a plane wave whose flux is a closed form;
// the example holds the resolved graded rod lens of the design relations and a uniform slab of the same rods' total
// cross-section, in two and three dimensions; the lens concentrates the wave, the uniform slab barely does, and around
// both the power balances to the field's steadiness; the three-dimensional runs share one grid of 1.25 mm cells.
#include "acoustics/GradedIndexDesign.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "coupling/EngineeredStructureVisualization.h"
#include "fdtd/WaveExperiment.h"
#include "functional/FunctionalStudy.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <numbers>

using namespace resonant;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2, kC = 343.0, kF = 2000.0, kP = 2.0;

// A plane wave P exp(-j k x) (e^{jwt}) on 96 x 40 cells of 1/32 wavelength, travelling along +x (or -x), with a run
// "without the structure" of half the amplitude.
std::shared_ptr<fdtd::FocusResult> planeWave(double direction = 1.0)
{
    auto r = std::make_shared<fdtd::FocusResult>();
    const double k = 2.0 * kPi * kF / kC;
    r->nx = 96;
    r->ny = 40;
    r->dx = kC / kF / 32.0;
    r->origin = Vec3(0.1, -0.05, 0.0);
    r->frequencyHz = kF;
    const size_t cells = static_cast<size_t>(r->nx) * static_cast<size_t>(r->ny);
    r->fluids.density.assign(cells, kRho);
    r->fluids.bulkModulus.assign(cells, kRho * kC * kC);
    for (int j = 0; j < r->ny; ++j)
        for (int i = 0; i < r->nx; ++i)
            r->field.push_back(std::polar(kP, -direction * k * (r->origin.x() + (i + 0.5) * r->dx)));
    r->hasReference = true;
    r->referenceFluids = r->fluids;
    for (const auto& p : r->field)
        r->referenceField.push_back(0.5 * p);
    return r;
}

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "metamaterials" / "f-energy-focusing-lens.resonant");
    EXPECT_TRUE(loaded.ok()) << loaded.message();
    return loaded ? std::move(loaded.value().project) : nullptr;
}

functional::FunctionalStructure structureOf(const Project& p, const std::string& id)
{
    auto all = functional::structuresOf(p);
    EXPECT_TRUE(all.ok()) << all.message();
    for (const auto& s : all.value())
        if (s.id == id)
            return s;
    ADD_FAILURE() << "no structure " << id;
    return {};
}

}  // namespace

TEST(FocusPowerBox, APlaneWaveCarriesItsIntensityThroughTheBoxAndBalances)
{
    const auto r = planeWave();
    const double k = 2.0 * kPi * kF / kC, omega = 2.0 * kPi * kF;
    // A box of 40 x 20 cells inside the region, its sides on cell faces.
    const Vec3 lower = r->origin + Vec3(20 * r->dx, 10 * r->dx, 0.0), upper = r->origin + Vec3(60 * r->dx, 30 * r->dx, 0.0);
    const auto box = fdtd::powerBox(*r, lower, upper);
    ASSERT_TRUE(box) << box.message();
    const fdtd::PowerBox& b = box.value();
    EXPECT_NEAR(b.lower.x(), lower.x(), 1e-12);
    EXPECT_NEAR(b.upper.y(), upper.y(), 1e-12);
    // Through each face Im(p_a conj(p_b)) / (2 omega rho) = P^2 sin(k dx) / (2 omega rho), per row of the side (20 rows).
    const double perRow = kP * kP * std::sin(k * r->dx) / (2.0 * omega * kRho);
    EXPECT_NEAR(b.with.front, 20.0 * perRow, 1e-12 * 20.0 * perRow);
    EXPECT_NEAR(b.with.rear, b.with.front, 1e-12 * b.with.front);
    EXPECT_NEAR(b.with.lowerSide, 0.0, 1e-12 * b.with.front);
    EXPECT_NEAR(b.with.upperSide, 0.0, 1e-12 * b.with.front);
    EXPECT_NEAR(b.with.relativeResidual(), 0.0, 1e-12);
    // ... which is the plane wave's intensity P^2 / (2 rho c) times the side's length, but for the grid's dispersion
    // sin(k dx) / (k dx) (0.994 at 32 cells per wavelength).
    const double continuum = kP * kP / (2.0 * kRho * kC) * 20.0 * r->dx;
    EXPECT_NEAR(b.with.front / continuum, std::sin(k * r->dx) / (k * r->dx), 1e-12);
    EXPECT_NEAR(b.with.front / continuum, 1.0, 0.01);
    // The run without the structure (half the amplitude) carries a quarter of the power.
    ASSERT_TRUE(b.hasWithout);
    EXPECT_NEAR(b.without.front, 0.25 * b.with.front, 1e-12 * b.with.front);
    const auto j = b.toJson();
    EXPECT_TRUE(j.contains("withStructure") && j.contains("withoutStructure"));
    EXPECT_NEAR(j["withStructure"]["frontInW"].get<double>(), b.with.front, 0.0);

    // A wave travelling the other way enters through the rear: the power "in through the front" is negative.
    const auto back = fdtd::powerBox(*planeWave(-1.0), lower, upper);
    ASSERT_TRUE(back) << back.message();
    EXPECT_NEAR(back.value().with.front, -b.with.front, 1e-12 * b.with.front);

    // Refused: a side through a cell that is not fluid; a rectangle outside the region or thinner than two cells.
    auto blocked = planeWave();
    blocked->fluids.density[static_cast<size_t>(20) + static_cast<size_t>(blocked->nx) * 15] = 0.0;
    EXPECT_FALSE(fdtd::powerBox(*blocked, lower, upper));
    EXPECT_FALSE(fdtd::powerBox(*r, r->origin - Vec3(0.01, 0.0, 0.0), upper));
    EXPECT_FALSE(fdtd::powerBox(*r, lower, lower + Vec3(r->dx, r->dx, 0.0)));
}

TEST(EnergyFocusingMetamaterial, TheExampleHoldsTheResolvedLensAndItsReferenceGeometry)
{
    const auto p = example();
    ASSERT_TRUE(p);
    const auto design = acoustics::designSechRodLens(0.01, 21, 8, 0.0035, 0.0015, 343.0);
    ASSERT_TRUE(design) << design.message();
    // The scene's rods: 168 graded ones with the design's radius of their row, 168 uniform ones with the same total
    // cross-section, every one a cylinder of a material without acoustic values (rigid in the full-wave solver).
    const Material* rodMaterial = p->materials.find(Id("mat-efm-rod"));
    ASSERT_NE(rodMaterial, nullptr);
    EXPECT_EQ(rodMaterial->property(PhysicsDomain::Acoustic, "density"), nullptr);
    int graded = 0, uniform = 0;
    double gradedArea = 0.0, uniformArea = 0.0, height = 0.0;
    p->scene.forEach([&](const SceneObject& o) {
        const std::string id = o.id().str();
        const bool isGraded = id.rfind("efm-rod-", 0) == 0, isUniform = id.rfind("efm-uniform-", 0) == 0;
        if (!isGraded && !isUniform)
            return;
        ASSERT_TRUE(o.state.geometry);
        EXPECT_EQ(o.state.geometry->kindId(), "cylinder");
        EXPECT_EQ(o.state.materialId, Id("mat-efm-rod"));
        const double r = o.state.geometry->parameters().at("radius");
        height = o.state.geometry->parameters().at("height");
        if (isGraded) {
            ++graded;
            gradedArea += kPi * r * r;
            const int row = std::stoi(id.substr(id.size() - 2)) - 1;
            EXPECT_NEAR(r, design.value().radii[static_cast<size_t>(row)], 1e-12) << id;
        } else {
            ++uniform;
            uniformArea += kPi * r * r;
        }
    });
    EXPECT_EQ(graded, 168);
    EXPECT_EQ(uniform, 168);
    EXPECT_NEAR(uniformArea / gradedArea, 1.0, 1e-6);
    EXPECT_NEAR(height, 0.13, 1e-12);
    // Sub-wavelength cells, below the design's long-wave limit, at the operating frequency.
    EXPECT_LT(0.01 * 5000.0 / 343.0, 0.25);
    EXPECT_GT(design.value().longWaveLimitHz, 5000.0);

    // The wave experiment: the uniform slab as the reference, the graded lens as the engineered configuration.
    const auto e = fdtd::waveExperimentOf(*p);
    ASSERT_TRUE(e) << e.message();
    ASSERT_NE(e.value().find("reference"), nullptr);
    ASSERT_NE(e.value().find("engineered"), nullptr);
    EXPECT_EQ(e.value().find("reference")->show, std::vector<std::string>{"efm-uniform"});
    EXPECT_EQ(e.value().find("engineered")->show, std::vector<std::string>{"efm-graded"});
    // Both configurations on one grid; at half the frequency the cells are twice 1.25 mm (the full run's cell, the
    // two-dimensional analyses' cell), and the rods are rigid cells of the grid.
    fdtd::WaveRunOptions half;
    half.frequencyScale = 0.5;
    const auto ref = fdtd::prepareConfiguration(*p, e.value(), "reference", half);
    const auto eng = fdtd::prepareConfiguration(*p, e.value(), "engineered", half);
    ASSERT_TRUE(ref && eng) << (ref ? eng.message() : ref.message());
    const fdtd::FdtdPlan& a = ref.value().prepared.plan;
    const fdtd::FdtdPlan& b = eng.value().prepared.plan;
    ASSERT_TRUE(a.allowed && b.allowed) << a.refusal << b.refusal;
    EXPECT_EQ(a.dimensions, 3);
    EXPECT_NEAR(a.dx, 2.0 * 0.00125, 0.01 * 0.0025);
    EXPECT_EQ(a.dx, b.dx);
    EXPECT_EQ(a.steps, b.steps);
    EXPECT_EQ(a.totalCells, b.totalCells);
    EXPECT_GT(a.rigidCells, 0u);
    EXPECT_GT(b.rigidCells, 0u);

    // The functional structures: the cell's bands, the lens and the uniform slab, each focusing experiment at the frequency f.
    EXPECT_EQ(structureOf(*p, "efm-cell").analysis.kind, coupling::kPeriodicBandsAnalysis);
    EXPECT_EQ(structureOf(*p, "efm-lens").analysis.kind, coupling::kStructureFocusingAnalysis);
    EXPECT_EQ(structureOf(*p, "efm-uniform").analysis.kind, coupling::kStructureFocusingAnalysis);
    ASSERT_NE(structureOf(*p, "efm-lens").parameter("f"), nullptr);
}

TEST(EnergyFocusingMetamaterial, TheGradedLensFocusesTheUniformSlabBarelyAndThePowerAroundBothBalances)
{
    const auto p = example();
    ASSERT_TRUE(p);
    const auto lens = coupling::runStructureFocusing(structureOf(*p, "efm-lens"), *p);
    ASSERT_TRUE(lens) << lens.message();
    const auto uniform = coupling::runStructureFocusing(structureOf(*p, "efm-uniform"), *p);
    ASSERT_TRUE(uniform) << uniform.message();
    const fdtd::FocusResult& l = *lens.value().result;
    const fdtd::FocusResult& u = *uniform.value().result;
    EXPECT_EQ(l.frequencyHz, 5000.0);
    EXPECT_NEAR(l.dx, 0.00125, 1e-12);
    EXPECT_LT(l.steadiness, 0.01);
    // The target is where this lens focuses in two dimensions (the three-dimensional run's design target): the energy
    // density there is several times that of the same wave without the lens, the peak on the axis.
    EXPECT_GT(l.gain, 2.5);
    EXPECT_NEAR(l.metrics.peakPosition.y(), 0.0, 2.0 * l.dx);
    EXPECT_NEAR(l.metrics.peakPosition.x(), lens.value().target.centre.x(), 0.01);
    // The uniform slab of the same rods concentrates far less (the finite slab's diffraction only).
    EXPECT_LT(u.gain, 1.6);
    EXPECT_GT(l.gain / u.gain, 2.0);
    // The design and the structure's bounds come with the run.
    EXPECT_NEAR(lens.value().design.value("centreIndex", 0.0), acoustics::rigidRodIndex(kPi * 0.35 * 0.35), 1e-12);
    EXPECT_NEAR(lens.value().structureBounds[0].x(), 0.06, 1e-9);
    EXPECT_NEAR(lens.value().structureBounds[1].x(), 0.14, 1e-9);

    // Around each slab (its box widened by a lattice constant along the wave, one and a half across), the power in
    // equals the power out to the field's steadiness: the rods absorb nothing. Each slab sends a part back, and the
    // lens draws power in from beside it.
    const Vec3 lower(0.05, -0.12, 0.0), upper(0.15, 0.12, 0.0);
    for (const fdtd::FocusResult* r : {&l, &u}) {
        const auto box = fdtd::powerBox(*r, lower, upper);
        ASSERT_TRUE(box) << box.message();
        ASSERT_TRUE(box.value().hasWithout);
        EXPECT_GT(box.value().without.front, 0.0);
        EXPECT_LT(std::abs(box.value().with.relativeResidual()), 1e-4);
        EXPECT_LT(std::abs(box.value().without.relativeResidual()), 1e-4);
        const double reflected = 1.0 - box.value().with.front / box.value().without.front;
        EXPECT_GT(reflected, 0.0);
        EXPECT_LT(reflected, 0.2);
    }
    const auto lensBox = fdtd::powerBox(l, lower, upper);
    EXPECT_LT(lensBox.value().with.lowerSide + lensBox.value().with.upperSide, 0.0);

    // The datasets the application shows are made from the run.
    EXPECT_TRUE(coupling::focusPressureDataset(lens.value().result));
    EXPECT_TRUE(coupling::focusIntensityDataset(lens.value().result));
    EXPECT_TRUE(coupling::focusGainDataset(lens.value().result));
    EXPECT_TRUE(coupling::focusDisplacementTracers(lens.value().result));

    // A free parameter can be set for one run; anything else is refused.
    EXPECT_FALSE(coupling::runStructureFocusing(structureOf(*p, "efm-lens"), *p, {{"no-such-parameter", 1.0}}));
    EXPECT_FALSE(coupling::runStructureFocusing(structureOf(*p, "efm-cell"), *p));
}
