// The FDTD solver's rigid piston on a suspension (REQ-CHAT-20261130-008): validated before anything
// uses it -
//   (a) against closed forms: the plane-wave transmission through a piston filling a duct, and the
//       natural frequency of a piston between two closed cavities against the lumped model;
//   (b) its energy balance: the work of the pressure equals the kinetic and spring energy plus the
//       damper's loss, and the field loses exactly the work it does through the piston's faces;
//   (c) the CPU reference against the CUDA backend;
//   (d) the change with the grid resolution, stated as the uncertainty.
#include "compute/Compute.h"
#include "fdtd/FdtdRun.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>

using namespace resonant;
using namespace resonant::fdtd;

namespace {

constexpr double kC = 340.0;
constexpr double kRho = 1.2;
constexpr double kPi = std::numbers::pi;

CellMaterial air() { return CellMaterial{"air", kRho, kC, 0.0, false, false}; }
CellMaterial wall() { return CellMaterial{"wall", kRho, kC, 0.0, true, false}; }

Waveform ricker(double f)
{
    Waveform w;
    w.kind = WaveformKind::Ricker;
    w.frequencyHz = f;
    return w;
}

// A 2D duct along x, `ny` cells high between rigid walls, open (absorbing) at both ends; with a piston,
// the column of cells at `pistonAt` is rigid and is the piston filling the duct.
Problem duct(double dx, int pistonAt, bool withPiston, double mass, double stiffness, double damping)
{
    Problem problem;
    GridSpec& g = problem.grid;
    const double length = 1.2, height = 0.02;
    g.nx = static_cast<int>(std::lround(length / dx));
    g.ny = static_cast<int>(std::lround(height / dx));
    g.nz = 1;
    g.dx = dx;
    g.boundary.fill(BoundaryKind::Rigid);
    g.boundary[XMin] = g.boundary[XMax] = BoundaryKind::Absorbing;
    g.materials = {air(), wall()};
    g.cellMaterial.assign(g.interiorCells(), 0);
    g.dt = 0.6 * stabilityLimit(dx, kC, 2);
    g.compute.threads = 1;
    const int at = static_cast<int>(std::lround(pistonAt * 2e-3 / dx));
    if (withPiston) {
        GridPiston q;
        q.axis = 0;
        q.mass = mass;
        q.stiffness = stiffness;
        q.damping = damping;
        q.label = "piston";
        for (int j = 0; j < g.ny; ++j) {
            g.cellMaterial[g.interiorIndex(at, j, 0)] = 1;
            q.cells.push_back({at, j, 0});
        }
        problem.pistons.push_back(q);
    }
    const int source = static_cast<int>(std::lround(0.2 / dx));
    for (int j = 0; j < g.ny; ++j)
        problem.sources.push_back({source, j, 0, 1.0, 0.0, ricker(500.0)});
    const int probe = static_cast<int>(std::lround(0.8 / dx));
    problem.probes = {{Id("after"), "after", Vec3::Zero(), probe, g.ny / 2, 0}};
    problem.steps = std::lround(0.03 / g.dt);
    return problem;
}

RunOutput mustRun(const Problem& problem)
{
    RunOutput out;
    const RunEnd end = run(problem, out);
    EXPECT_EQ(end.kind, RunEnd::Kind::Completed) << end.message;
    return out;
}

// The record's Fourier component at f (the whole record: the pulse has died away at its end).
std::complex<double> component(const std::vector<double>& x, double dt, double f)
{
    std::complex<double> sum = 0.0;
    for (size_t n = 0; n < x.size(); ++n)
        sum += x[n] * std::polar(1.0, -2.0 * kPi * f * static_cast<double>(n + 1) * dt);
    return sum * dt;
}

// A piston filling a duct of height H (per metre along the invariant direction): T = p_t / p_i =
// 1 / (1 + Z_m / (2 H rho c)), Z_m = d + j (w m - k / w), e^{+jwt}.
std::complex<double> transmission(double f, double height, double m, double k, double d)
{
    const double w = 2.0 * kPi * f;
    const std::complex<double> zm(d, w * m - k / w);
    return 1.0 / (1.0 + zm / (2.0 * height * kRho * kC));
}

struct Transmission {
    std::vector<double> frequencies;
    std::vector<std::complex<double>> measured;
};

Transmission measureTransmission(double dx, double m, double k, double d)
{
    const RunOutput with = mustRun(duct(dx, 250, true, m, k, d));
    const RunOutput without = mustRun(duct(dx, 250, false, m, k, d));
    Transmission t;
    for (double f = 250.0; f <= 1000.0; f += 25.0) {
        t.frequencies.push_back(f);
        // The ratio of the two records' Fourier components is the transfer in the e^{+jwt} convention. The
        // piston is a rigid slab one cell thick: the wave crosses that cell at once instead of in dx / c, which
        // advances it by e^{+j w dx / c}; removed, what is left is the thin piston of the closed form.
        t.measured.push_back(component(with.probes[0].pressure, with.dt, f) / component(without.probes[0].pressure, without.dt, f) *
                             std::polar(1.0, -2.0 * kPi * f * dx / kC));
    }
    return t;
}

// The suspension per metre: a 500 Hz resonance on 0.01 kg/m, lightly damped.
constexpr double kMass = 0.01, kStiffness = kMass * (2.0 * kPi * 500.0) * (2.0 * kPi * 500.0), kDamping = 2.0;

}  // namespace

TEST(FdtdPiston, APistonFillingADuctTransmitsAsTheClosedForm)
{
    // (a) The transmitted pressure through the piston against p_t / p_i = 1 / (1 + Z_m / (2 H rho c)) between
    // 250 Hz and 1 kHz: through the stiffness-controlled band, the resonance (500 Hz) and the mass-controlled band.
    const Transmission t = measureTransmission(2e-3, kMass, kStiffness, kDamping);
    double worst = 0.0;
    for (size_t n = 0; n < t.frequencies.size(); ++n) {
        const std::complex<double> exact = transmission(t.frequencies[n], 0.02, kMass, kStiffness, kDamping);
        worst = std::max(worst, std::abs(t.measured[n] - exact));
        EXPECT_NEAR(std::abs(t.measured[n]), std::abs(exact), 0.02) << t.frequencies[n] << " Hz";
        EXPECT_NEAR(std::arg(t.measured[n] / exact), 0.0, 0.05) << t.frequencies[n] << " Hz";
    }
    // At the resonance the suspension's reactance vanishes and only its damper reflects.
    EXPECT_NEAR(std::abs(transmission(500.0, 0.02, kMass, kStiffness, kDamping)), 1.0 / (1.0 + kDamping / (2.0 * 0.02 * kRho * kC)), 1e-12);
    EXPECT_LT(worst, 0.02);
    std::printf("[piston] duct transmission, 2 mm cells, 250 Hz - 1 kHz: largest |T - T_closed form| %.4f\n", worst);
}

TEST(FdtdPiston, APistonBetweenTwoClosedCavitiesRingsAtTheLumpedFrequency)
{
    // (a) In 3D: a square tube 20 x 20 mm closed at both ends, 2 x 30 mm long, with a piston across it between
    // the two cavities. The piston moves against its spring and the two air springs K S^2 / V each:
    // f = sqrt((k + 2 K S^2 / V) / m) / 2 pi, the lumped model (the cavities small against the wavelength).
    const double dx = 2e-3;
    GridSpec g;
    g.nx = 10;
    g.ny = 10;
    g.nz = 31;  // 15 cells of cavity, the piston, 15 cells of cavity
    g.dx = dx;
    g.boundary.fill(BoundaryKind::Rigid);
    g.materials = {air(), wall()};
    g.cellMaterial.assign(g.interiorCells(), 0);
    g.dt = 0.6 * stabilityLimit(dx, kC, 3);
    g.compute.threads = 2;
    auto created = FdtdSolver::create(g);
    ASSERT_TRUE(created) << created.message();
    auto solver = created.take();
    GridPiston q;
    q.axis = 2;
    q.mass = 0.002;
    q.stiffness = 2000.0;
    q.damping = 0.0;
    for (int j = 0; j < g.ny; ++j)
        for (int i = 0; i < g.nx; ++i)
            q.cells.push_back({i, j, 15});
    // The piston's cells must be rigid: refused before the grid says so.
    EXPECT_FALSE(solver->addPiston(q).ok());
    for (const auto& c : q.cells)
        g.cellMaterial[g.interiorIndex(c[0], c[1], c[2])] = 1;
    created = FdtdSolver::create(g);
    ASSERT_TRUE(created) << created.message();
    solver = created.take();
    ASSERT_TRUE(solver->addPiston(q).ok());
    solver->addSource({5, 5, 3, 1e-3, 0.0, ricker(150.0)});
    const double area = 0.02 * 0.02, volume = area * 15 * dx, bulk = kRho * kC * kC;
    const double lumped = std::sqrt((q.stiffness + 2.0 * bulk * area * area / volume) / q.mass) / (2.0 * kPi);
    // The piston's velocity after the pulse: its zero crossings give the frequency.
    const long settle = std::lround(0.02 / g.dt), steps = std::lround(0.2 / g.dt);
    std::vector<double> crossings;
    double previous = 0.0;
    for (long n = 0; n < steps; ++n) {
        solver->step();
        const double v = solver->pistonState(0).velocity;
        if (n > settle && previous < 0.0 && v >= 0.0)
            crossings.push_back((static_cast<double>(n) - v / (v - previous)) * g.dt);
        previous = v;
    }
    ASSERT_GT(crossings.size(), 10u);
    const double measured = static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
    // The cavities are 30 mm long: their own first mode is near 5.7 kHz, far above; the staircase is exact
    // here (a square tube), so the remaining difference is the cavities' finite size against the wavelength.
    EXPECT_NEAR(measured / lumped, 1.0, 0.01) << "measured " << measured << " Hz, lumped " << lumped << " Hz";
    std::printf("[piston] between two cavities: %.2f Hz against the lumped %.2f Hz (%+.3f %%)\n", measured, lumped, 100.0 * (measured / lumped - 1.0));
}

TEST(FdtdPiston, ThePistonsLedgerAndTheFieldsCloseToRounding)
{
    // (b) A closed rigid 2D box in two chambers joined by a piston wall; a pulse in the left chamber.
    for (double damping : {0.0, 5.0}) {
        GridSpec g;
        g.nx = 120;
        g.ny = 30;
        g.dx = 2e-3;
        g.boundary.fill(BoundaryKind::Rigid);
        g.materials = {air(), wall()};
        g.cellMaterial.assign(g.interiorCells(), 0);
        GridPiston q;
        q.axis = 0;
        q.mass = kMass;
        q.stiffness = kStiffness;
        q.damping = damping;
        for (int j = 0; j < g.ny; ++j) {
            g.cellMaterial[g.interiorIndex(60, j, 0)] = 1;
            q.cells.push_back({60, j, 0});
        }
        g.dt = 0.6 * stabilityLimit(g.dx, kC, 2);
        g.compute.threads = 1;
        auto created = FdtdSolver::create(g);
        ASSERT_TRUE(created) << created.message();
        auto solver = created.take();
        ASSERT_TRUE(solver->addPiston(q).ok());
        // An audited box may not contain the piston: its audit does not follow the piston's faces.
        EXPECT_FALSE(solver->addEnergyBox({"across", 50, 70, 0, 30, 0, 1}).ok());
        // A point source keeps adding what is left of its waveform's integral after the waveform ends (a
        // truncated Ricker wavelet leaves about 1e-8 of its peak; the closed-box tests allow for it). An audited
        // box around the source, away from the piston, gives the work the source does, so the whole field's
        // ledger closes: energy() changes by the source's work less the field's work on the piston.
        solver->addSource({20, 15, 0, 1.0, 0.0, ricker(800.0)});
        const auto sourceBox = solver->addEnergyBox({"source", 10, 30, 0, 30, 0, 1});
        ASSERT_TRUE(sourceBox) << sourceBox.message();
        const long sourceEnd = std::lround(4.0 / 800.0 / g.dt);
        for (long n = 0; n < sourceEnd; ++n)
            solver->step();
        const double fieldStart = solver->energy();
        const double fieldWorkStart = solver->pistonState(0).fieldWork;
        const double sourceWorkStart = solver->energyAudit(sourceBox.value()).sourceWork;
        double largestFieldResidual = 0.0, largestPistonResidual = 0.0, largestShare = 0.0;
        for (long n = 0; n < 8000; ++n) {
            solver->step();
            const PistonState s = solver->pistonState(0);
            // The field loses exactly what it gives the piston through its faces (and gains what the source still adds).
            const double sourceWork = solver->energyAudit(sourceBox.value()).sourceWork - sourceWorkStart;
            largestFieldResidual = std::max(largestFieldResidual, std::abs(solver->energy() - fieldStart + (s.fieldWork - fieldWorkStart) - sourceWork));
            // The piston: work = kinetic + spring + dissipated.
            largestPistonResidual = std::max(largestPistonResidual, std::abs(s.residual()));
            largestShare = std::max(largestShare, (s.kinetic + s.spring) / fieldStart);
        }
        EXPECT_LT(largestFieldResidual, 1e-11 * fieldStart) << "damping " << damping;
        EXPECT_LT(largestPistonResidual, 1e-11 * fieldStart) << "damping " << damping;
        EXPECT_GT(largestShare, 1e-3);  // the piston takes part
        std::printf("[piston] ledger, damping %.0f: field residual %.2e, piston residual %.2e of the field's energy; the piston held up to %.3f of it\n",
                    damping, largestFieldResidual / fieldStart, largestPistonResidual / fieldStart, largestShare);
        const PistonState s = solver->pistonState(0);
        // The two works are one exchange seen from each side: they differ by the leapfrog's end terms only.
        EXPECT_NEAR(s.work, s.fieldWork, 0.05 * std::abs(s.fieldWork) + 1e-3 * fieldStart);
        if (damping == 0.0) {
            EXPECT_EQ(s.dissipated, 0.0);
        } else {
            EXPECT_GT(s.dissipated, 0.01 * fieldStart);
            EXPECT_LT(solver->energy(), fieldStart);
        }
    }
}

TEST(FdtdPiston, TheCudaBackendGivesTheCpuReferencesNumbers)
{
    // (c) The duct with its piston on both backends: probes and the piston's traces and ledger.
    Problem problem = duct(2e-3, 250, true, kMass, kStiffness, kDamping);
    problem.steps = std::lround(0.01 / problem.grid.dt);
    compute::ComputeOptions cuda;
    cuda.backend = compute::ComputeBackend::Cuda;
    if (const Status usable = compute::checkBackend(cuda, problem.grid.stateBytes()); !usable)
        GTEST_SKIP() << "CUDA comparison not run: " << usable.message();
    const RunOutput cpu = mustRun(problem);
    problem.grid.compute = cuda;
    const RunOutput gpu = mustRun(problem);
    EXPECT_NE(gpu.backend.find("CUDA on "), std::string::npos) << gpu.backend;
    ASSERT_EQ(cpu.probes[0].pressure.size(), gpu.probes[0].pressure.size());
    double scale = 0.0, difference = 0.0;
    for (size_t n = 0; n < cpu.probes[0].pressure.size(); ++n) {
        scale = std::max(scale, std::abs(cpu.probes[0].pressure[n]));
        difference = std::max(difference, std::abs(cpu.probes[0].pressure[n] - gpu.probes[0].pressure[n]));
    }
    EXPECT_LE(difference, 1e-12 * scale);
    ASSERT_EQ(cpu.pistons.size(), 1u);
    ASSERT_EQ(gpu.pistons.size(), 1u);
    double vScale = 0.0, vDifference = 0.0;
    for (size_t n = 0; n < cpu.pistons[0].velocity.size(); ++n) {
        vScale = std::max(vScale, std::abs(cpu.pistons[0].velocity[n]));
        vDifference = std::max(vDifference, std::abs(cpu.pistons[0].velocity[n] - gpu.pistons[0].velocity[n]));
    }
    EXPECT_GT(vScale, 0.0);
    EXPECT_LE(vDifference, 1e-12 * vScale);
    EXPECT_NEAR(gpu.pistons[0].final.work, cpu.pistons[0].final.work, 1e-12 * std::abs(cpu.pistons[0].final.work));
    EXPECT_NEAR(gpu.pistons[0].final.residual(), 0.0, 1e-12 * std::abs(cpu.pistons[0].final.work) + 1e-30);
    std::printf("[piston] CPU against %s: probe %.2e, piston velocity %.2e (relative to the largest)\n", gpu.backend.c_str(), difference / scale,
                vDifference / vScale);
}

TEST(FdtdPiston, TheChangeWithTheGridResolutionIsTheStatedUncertainty)
{
    // (d) The transmission at 4, 2 and 1 mm cells: the error against the closed form falls as the cells
    // shrink, and the change between the two finer grids bounds the finer one's error.
    std::vector<double> errors;
    std::vector<Transmission> runs;
    for (double dx : {4e-3, 2e-3, 1e-3}) {
        runs.push_back(measureTransmission(dx, kMass, kStiffness, kDamping));
        double worst = 0.0;
        for (size_t n = 0; n < runs.back().frequencies.size(); ++n)
            worst = std::max(worst, std::abs(runs.back().measured[n] - transmission(runs.back().frequencies[n], 0.02, kMass, kStiffness, kDamping)));
        errors.push_back(worst);
    }
    double change = 0.0;
    for (size_t n = 0; n < runs[1].frequencies.size(); ++n)
        change = std::max(change, std::abs(runs[2].measured[n] - runs[1].measured[n]));
    EXPECT_LT(errors[2], errors[0]) << errors[0] << " " << errors[1] << " " << errors[2];
    EXPECT_LE(errors[2], change + 0.005) << "the 1 mm error " << errors[2] << " against the 2 mm-to-1 mm change " << change;
    EXPECT_LT(change, 0.02);
    std::printf("[piston] grid: error against the closed form %.4f (4 mm), %.4f (2 mm), %.4f (1 mm); change 2 mm -> 1 mm %.4f\n", errors[0], errors[1],
                errors[2], change);
}

TEST(FdtdPiston, BadPistonsAreRefusedWithTheReason)
{
    GridSpec g;
    g.nx = 20;
    g.ny = 10;
    g.dx = 2e-3;
    g.boundary.fill(BoundaryKind::Rigid);
    g.materials = {air(), wall()};
    g.cellMaterial.assign(g.interiorCells(), 0);
    for (int j = 0; j < 10; ++j) {
        g.cellMaterial[g.interiorIndex(10, j, 0)] = 1;
        g.cellMaterial[g.interiorIndex(0, j, 0)] = 1;
    }
    g.dt = 0.6 * stabilityLimit(g.dx, kC, 2);
    auto created = FdtdSolver::create(g);
    ASSERT_TRUE(created) << created.message();
    auto solver = created.take();
    GridPiston q;
    q.axis = 0;
    q.mass = 0.01;
    q.stiffness = 100.0;
    EXPECT_FALSE(solver->addPiston(q).ok());  // no cells
    q.cells = {{10, 0, 0}, {11, 1, 0}};
    EXPECT_FALSE(solver->addPiston(q).ok());  // not one plane
    q.cells = {{0, 0, 0}};
    EXPECT_FALSE(solver->addPiston(q).ok());  // at the region's edge
    q.cells = {{10, 0, 0}, {10, 0, 0}};
    EXPECT_FALSE(solver->addPiston(q).ok());  // a cell twice
    q.cells = {{10, 0, 0}};
    q.axis = 2;
    EXPECT_FALSE(solver->addPiston(q).ok());  // z in 2D
    q.axis = 0;
    q.mass = 0.0;
    EXPECT_FALSE(solver->addPiston(q).ok());  // no mass
    q.mass = 1e-9;
    const Status tooLight = solver->addPiston(q);
    EXPECT_FALSE(tooLight.ok());  // the step cannot follow it
    EXPECT_NE(tooLight.message().find("limit"), std::string::npos) << tooLight.message();
    q.mass = 0.01;
    q.cells = {{9, 0, 0}};
    EXPECT_FALSE(solver->addPiston(q).ok());  // not rigid
    q.cells = {{10, 0, 0}};
    EXPECT_TRUE(solver->addPiston(q).ok());
    EXPECT_EQ(solver->pistonCount(), 1u);
}
