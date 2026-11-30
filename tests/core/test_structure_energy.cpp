// Energy verification for finite structures (RES-META-025): the solver's audit of a box (source work, flux
// through each face, absorption, resonators, stored energy) closing to rounding; a plane wave's flux
// against its closed form; the incident energy of a pulse split into reflected, transmitted, absorbed, taken
// by resonators and stored, with the residual reported; attenuation told apart from reflection; the audit
// against the spectra of the same experiment (two measurements of the same thing).
#include "fdtd/StructureExperiment.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::fdtd;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2, kC = 343.0;

acoustics::StructureMaterial fluid(const std::string& id, double density, double speed, double attenuation = 0.0)
{
    acoustics::StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    m.attenuation = attenuation;
    return m;
}

acoustics::StructureMaterials materials()
{
    acoustics::StructureMaterials m;
    for (const auto& s : {fluid("air", kRho, kC), fluid("heavy", 4.8, 200.0), fluid("dense", 2000.0, 700.0), fluid("foam", 2.4, 300.0, 6.0)})
        m.byId.emplace(s.id, s);
    return m;
}

PlaneWaveOptions options(std::vector<double> frequencies, double maxFrequency)
{
    PlaneWaveOptions o;
    o.frequenciesHz = std::move(frequencies);
    o.maxFrequencyHz = maxFrequency;
    o.background = fluid("air", kRho, kC);
    return o;
}

}  // namespace

TEST(EnergyAudit, ABoxBalancesSourceWorkFluxAbsorptionAndStoredEnergyToRounding)
{
    // An open two-dimensional region with a lossy block, a rigid block and a source; three boxes: around the
    // source, around the lossy block, and the whole region.
    GridSpec g;
    g.nx = 120;
    g.ny = 90;
    g.dx = 2e-3;
    g.materials = {CellMaterial{"air", kRho, kC, 0.0, false, false}, CellMaterial{"lossy", 3.0, 250.0, 8.0, false, false},
                   CellMaterial{"rigid", 0.0, 0.0, 0.0, true, false}};
    g.cellMaterial.assign(g.interiorCells(), 0);
    for (int j = 30; j < 60; ++j)
        for (int i = 70; i < 95; ++i)
            g.cellMaterial[g.interiorIndex(i, j, 0)] = 1;
    for (int j = 10; j < 20; ++j)
        for (int i = 40; i < 60; ++i)
            g.cellMaterial[g.interiorIndex(i, j, 0)] = 2;
    g.boundary.fill(BoundaryKind::Absorbing);
    g.dt = 0.8 * stabilityLimit(g.dx, kC, 2);
    g.compute.threads = 2;
    auto created = FdtdSolver::create(g);
    ASSERT_TRUE(created) << created.message();
    std::unique_ptr<FdtdSolver> solver = created.take();
    Waveform w;
    w.kind = WaveformKind::Ricker;
    w.frequencyHz = 3000.0;
    solver->addSource({30, 45, 0, 1.0, 0.0, w});
    const size_t aroundSource = solver->addEnergyBox({"source", 20, 40, 35, 55, 0, 1}).value();
    const size_t aroundBlock = solver->addEnergyBox({"block", 65, 100, 25, 65, 0, 1}).value();
    const size_t whole = solver->addEnergyBox({"region", 0, 120, 0, 90, 0, 1}).value();
    EXPECT_EQ(solver->energyBoxCount(), 3u);
    double throughput = 0.0;
    for (int n = 0; n < 2500; ++n) {
        solver->step();
        if (n % 50 == 49) {
            const EnergyAudit& s = solver->energyAudit(aroundSource);
            throughput = std::max(throughput, s.sourceWork);
            for (size_t b : {aroundSource, aroundBlock, whole}) {
                const double residual = solver->energyAudit(b).residual(solver->boxEnergy(b));
                ASSERT_LT(std::abs(residual), 1e-10 * std::max(throughput, 1e-300)) << "box " << b << " step " << n;
            }
        }
    }
    const EnergyAudit& source = solver->energyAudit(aroundSource);
    const EnergyAudit& block = solver->energyAudit(aroundBlock);
    const EnergyAudit& region = solver->energyAudit(whole);
    ASSERT_GT(source.sourceWork, 0.0);
    // The source's work left its box (nothing absorbs there, and the field has gone).
    EXPECT_NEAR(source.totalOutflow(), source.sourceWork, 1e-3 * source.sourceWork);
    EXPECT_EQ(source.absorbed, 0.0);
    // The lossy block's box: no source; more came in than went out, and the difference was absorbed.
    EXPECT_EQ(block.sourceWork, 0.0);
    EXPECT_GT(block.absorbed, 0.01 * source.sourceWork);
    EXPECT_NEAR(-block.totalOutflow(), block.absorbed + solver->boxEnergy(aroundBlock), 1e-9 * source.sourceWork);
    // The whole region: the source's work went into the absorbing boundaries and the block.
    EXPECT_NEAR(region.sourceWork, source.sourceWork, 1e-12 * source.sourceWork);
    EXPECT_NEAR(region.absorbed, block.absorbed, 1e-12 * source.sourceWork);
    EXPECT_NEAR(region.totalOutflow() + region.absorbed + solver->boxEnergy(whole), region.sourceWork, 1e-9 * region.sourceWork);
    EXPECT_NEAR(solver->boxEnergy(whole), solver->boxEnergy({"same", 0, 120, 0, 90, 0, 1}), 0.0);
    for (double f : region.outflow)
        EXPECT_GE(f, -1e-12 * region.sourceWork);  // nothing comes back from the absorbing layers (beyond their small reflection)
    // Refusals.
    EXPECT_FALSE(solver->addEnergyBox({"empty", 10, 10, 0, 5, 0, 1}));
    EXPECT_FALSE(solver->addEnergyBox({"outside", 0, 121, 0, 5, 0, 1}));
}

TEST(EnergyAudit, APlaneWavesFluxIsItsIntensityTimesTheAreaAndTime)
{
    // A duct two cells high: a continuous plane wave of pressure amplitude P carries P^2 / (2 rho c) per unit
    // area. The flux through a box face over whole periods of the steady state against that closed form.
    GridSpec g;
    g.nx = 900;
    g.ny = 2;
    g.dx = 2e-3;
    g.materials = {CellMaterial{"air", kRho, kC, 0.0, false, false}};
    g.boundary.fill(BoundaryKind::Rigid);
    g.boundary[XMin] = BoundaryKind::Absorbing;
    g.boundary[XMax] = BoundaryKind::Absorbing;
    g.pmlCells = 20;
    g.dt = 0.7 * g.dx / kC;
    g.compute.threads = 1;
    auto created = FdtdSolver::create(g);
    ASSERT_TRUE(created);
    std::unique_ptr<FdtdSolver> solver = created.take();
    Waveform w;
    w.kind = WaveformKind::Continuous;
    w.frequencyHz = 2000.0;
    for (int j = 0; j < 2; ++j)
        solver->addSource({100, j, 0, 1.0, 0.0, w});
    const size_t box = solver->addEnergyBox({"downstream", 400, 600, 0, 2, 0, 1}).value();
    const long period = std::lround(1.0 / (2000.0 * g.dt));
    // Reach the steady state at the box, then measure over 40 periods.
    for (long n = 0; n < 6000; ++n)
        solver->step();
    const double before = solver->energyAudit(box).outflow[XMax];
    double peak = 0.0;
    for (long n = 0; n < 40 * period; ++n) {
        solver->step();
        peak = std::max(peak, std::abs(solver->pressure(600, 0)));
    }
    const double carried = solver->energyAudit(box).outflow[XMax] - before;
    const double height = 2 * g.dx, seconds = 40.0 * static_cast<double>(period) * g.dt;
    const double expected = peak * peak / (2.0 * kRho * kC) * height * seconds;
    EXPECT_NEAR(carried, expected, 0.01 * expected);
    // What enters the box's front face leaves through its rear face; nothing crosses the rigid walls.
    EXPECT_NEAR(-solver->energyAudit(box).outflow[XMin], solver->energyAudit(box).outflow[XMax] + solver->boxEnergy(box), 1e-9 * expected + 1e-3 * std::abs(carried));
    EXPECT_EQ(solver->energyAudit(box).outflow[YMin], 0.0);
    EXPECT_EQ(solver->energyAudit(box).outflow[YMax], 0.0);
}

TEST(StructureEnergy, IncidentEnergyIsReflectedTransmittedAbsorbedOrStoredWithTheResidualReported)
{
    // A lossless periodic stack: nothing is absorbed, and the audit closes.
    Assembly stack;
    stack.cell = layeredCell(0.03, 0.01, "air", "heavy");
    stack.counts = {6, 1, 1};
    std::vector<double> f;
    for (double x = 300.0; x <= 6000.0; x += 100.0)
        f.push_back(x);
    PlaneWaveOptions o = options(f, 6000.0);
    o.cellSize = 1e-3;
    const auto lossless = planeWaveResponse(stack, materials(), o);
    ASSERT_TRUE(lossless) << lossless.message();
    const PlaneWaveEnergy& e = lossless.value().energy;
    ASSERT_TRUE(e.available);
    ASSERT_GT(e.incident, 0.0);
    EXPECT_LT(std::abs(e.residual), 1e-9 * e.incident);
    EXPECT_LT(e.largestResidual, 1e-9 * e.incident);
    EXPECT_EQ(e.absorbed, 0.0);
    EXPECT_EQ(e.intoResonators, 0.0);
    EXPECT_EQ(e.sideWalls, 0.0);
    EXPECT_NEAR(e.emptyDuctLoss, 0.0, 1e-6 * e.incident);
    EXPECT_NEAR(e.reflected + e.transmitted + e.stored, e.incident, 1e-6 * e.incident);
    EXPECT_GT(e.fraction(e.reflected), 0.2);    // the stop band reflects part of the pulse's spectrum
    EXPECT_GT(e.fraction(e.transmitted), 0.2);
    EXPECT_LT(e.fraction(e.stored), 1e-3);
    // The same fractions from the spectra of the experiment, weighted by the pulse's own spectrum: the probes
    // and the flux audit are two measurements of the same energies.
    double weight = 0.0, reflected = 0.0, transmitted = 0.0;
    for (size_t n = 0; n < f.size(); ++n) {
        weight += lossless.value().incidentPower[n];
        reflected += lossless.value().incidentPower[n] * lossless.value().reflectedPower[n];
        transmitted += lossless.value().incidentPower[n] * lossless.value().transmittedPower[n];
    }
    EXPECT_NEAR(e.fraction(e.reflected), reflected / weight, 0.02);
    EXPECT_NEAR(e.fraction(e.transmitted), transmitted / weight, 0.02);

    // An attenuating layer: apparent attenuation split into what was reflected and what was absorbed.
    Assembly foam;
    foam.cell.lattice = Lattice::chain(0.06);
    foam.cell.matrixMaterialId = "foam";
    const auto lossy = planeWaveResponse(foam, materials(), o);
    ASSERT_TRUE(lossy) << lossy.message();
    const PlaneWaveEnergy& a = lossy.value().energy;
    EXPECT_LT(std::abs(a.residual), 1e-9 * a.incident);
    EXPECT_GT(a.fraction(a.absorbed), 0.3);
    EXPECT_GT(a.fraction(a.reflected), 0.01);
    EXPECT_NEAR(a.reflected + a.transmitted + a.absorbed + a.stored, a.incident, 1e-6 * a.incident);
    double absorbedBySpectra = 0.0;
    weight = 0.0;
    for (size_t n = 0; n < f.size(); ++n) {
        weight += lossy.value().incidentPower[n];
        absorbedBySpectra += lossy.value().incidentPower[n] * lossy.value().remainder[n];
    }
    EXPECT_NEAR(a.fraction(a.absorbed), absorbedBySpectra / weight, 0.02);
    const nlohmann::json j = a.toJson();
    EXPECT_EQ(j["unit"], "J/m");
    EXPECT_NEAR(j["fractions"]["absorbed"].get<double>(), a.fraction(a.absorbed), 1e-12);

    // Resonators: what they took from the field is what they hold and have dissipated.
    Assembly array;
    array.cell.lattice = Lattice::chain(0.06);
    array.cell.matrixMaterialId = "air";
    array.cell.thickness = 0.02;
    array.cell.resonators.push_back({"h", "helmholtz", Vec3(0.031, 0, 0), {{"cavityVolume", 2e-6}, {"neckArea", 4e-6}, {"neckLength", 0.006}, {"lossFactor", 0.05}}});
    array.counts = {4, 1, 1};
    PlaneWaveOptions ro = options({500.0, 995.0, 2000.0}, 2500.0);
    ro.cellSize = 2e-3;
    const auto resonant = planeWaveResponse(array, materials(), ro);
    ASSERT_TRUE(resonant) << resonant.message();
    const PlaneWaveEnergy& r = resonant.value().energy;
    EXPECT_LT(std::abs(r.residual), 1e-9 * r.incident);
    EXPECT_GT(r.fraction(r.intoResonators), 0.01);
    EXPECT_NEAR(r.intoResonators, r.resonatorStored + r.resonatorDissipated, 2e-3 * r.intoResonators);
    EXPECT_NEAR(r.reflected + r.transmitted + r.intoResonators + r.stored, r.incident, 1e-6 * r.incident);
    EXPECT_EQ(r.absorbed, 0.0);  // the air is lossless: the loss is the resonators' resistance, and it is booked there

    // Without the audit the experiment still gives its spectra, and says the balance is not available.
    // (A short, coarse run is enough: only whether the balance is offered is checked.)
    PlaneWaveOptions po = options({1000.0, 2000.0}, 2500.0);
    po.cellSize = 4e-3;
    po.energyBalance = false;
    const auto plain = planeWaveResponse(stack, materials(), po);
    ASSERT_TRUE(plain);
    EXPECT_FALSE(plain.value().energy.available);
}
