// Local resonators coupled to the acoustic field (RES-META-022): a lumped resonator attached to a cell of the
// full-wave grid against the side-branch closed form; the hybridization gap of a periodic array against the
// transfer-matrix product; the energy of field and resonator together; the resonance following its physical
// parameters (not a notch placed in a response); resonators taken from a unit cell's description; refusals.
#include "fdtd/FdtdRun.h"
#include "fdtd/StructureGrid.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::fdtd;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2, kC = 343.0;

// A duct two cells high with rigid sides and absorbing ends: a column of sources radiates plane waves.
GridSpec duct(int nx, double dx)
{
    GridSpec g;
    g.nx = nx;
    g.ny = 2;
    g.dx = dx;
    g.materials = {CellMaterial{"air", kRho, kC, 0.0, false, false}};
    g.boundary.fill(BoundaryKind::Rigid);
    g.boundary[XMin] = BoundaryKind::Absorbing;
    g.boundary[XMax] = BoundaryKind::Absorbing;
    g.pmlCells = 16;
    g.dt = 0.7 * dx / kC;
    g.compute.threads = 1;  // two rows: threads would only wait for each other
    return g;
}

// One physical resonator on the duct's cross-section, shared by the two rows: two halves in parallel.
void attach(Problem& problem, int i, double mass, double resistance, double compliance)
{
    for (int j = 0; j < 2; ++j)
        problem.resonators.push_back({i, j, 0, 2.0 * mass, 2.0 * resistance, 0.5 * compliance, "r" + std::to_string(i)});
}

RunOutput pulse(Problem problem, int source, int probe, double seconds, double pulseHz)
{
    Waveform w;
    w.kind = WaveformKind::Ricker;
    w.frequencyHz = pulseHz;
    for (int j = 0; j < problem.grid.ny; ++j)
        problem.sources.push_back({source, j, 0, 1.0, 0.0, w});
    problem.probes = {{Id("p"), "p", Vec3::Zero(), probe, 0, 0}};
    problem.steps = std::lround(seconds / problem.grid.dt);
    RunOutput out;
    const RunEnd end = run(problem, out);
    EXPECT_EQ(end.kind, RunEnd::Kind::Completed) << end.message;
    return out;
}

Complex component(const std::vector<double>& signal, double dt, double f)
{
    Complex sum = 0.0;
    for (size_t n = 0; n < signal.size(); ++n)
        sum += signal[n] * std::polar(1.0, -2.0 * kPi * f * static_cast<double>(n) * dt);
    return sum;
}

Complex branchImpedance(double f, double mass, double resistance, double compliance)
{
    const double w = 2.0 * kPi * f;
    return Complex(resistance, w * mass - 1.0 / (w * compliance));
}

}  // namespace

TEST(LumpedResonator, ASideBranchOnADuctTransmitsAsTheClosedForm)
{
    // Per metre of depth: a neck 2 mm wide and 12 mm long (M = rho l / w) on a cavity of 8 cm^2 (C = A / (rho c^2)).
    const double dx = 2e-3, h = 2 * dx;
    const double mass = kRho * 0.012 / 0.002, compliance = 8e-4 / (kRho * kC * kC);
    const double f0 = 1.0 / (2.0 * kPi * std::sqrt(mass * compliance));
    const double resistance = 0.05 * std::sqrt(mass / compliance);
    EXPECT_NEAR(f0, kC / (2.0 * kPi) * std::sqrt(0.002 / (8e-4 * 0.012)), 1e-9);
    Problem reference;
    reference.grid = duct(1500, dx);
    Problem loaded = reference;
    attach(loaded, 700, mass, resistance, compliance);
    const double seconds = 0.08;
    const RunOutput without = pulse(reference, 300, 1100, seconds, 1500.0);
    const RunOutput with = pulse(loaded, 300, 1100, seconds, 1500.0);
    // T = |2 Zb / (2 Zb + Zd)|^2 with the duct's plane-wave impedance per metre of depth, Zd = rho c / h.
    const double zd = kRho * kC / h;
    for (double f : {0.5 * f0, 0.9 * f0, f0, 1.1 * f0, 2.0 * f0, 3.0 * f0}) {
        const Complex zb = branchImpedance(f, mass, resistance, compliance);
        const double expected = std::norm(2.0 * zb / (2.0 * zb + zd));
        const double measured = std::norm(component(with.probes[0].pressure, with.dt, f) / component(without.probes[0].pressure, without.dt, f));
        EXPECT_NEAR(measured, expected, 0.01 + 0.02 * expected) << f;
    }
    // At resonance almost nothing passes: the branch short-circuits the duct. It is a reflection, not a loss:
    // the resistance dissipates a small part only.
    const double atResonance = std::norm(component(with.probes[0].pressure, with.dt, f0) / component(without.probes[0].pressure, without.dt, f0));
    EXPECT_LT(atResonance, 0.05);
    ASSERT_EQ(with.resonatorFlow.size(), 2u);
    EXPECT_EQ(with.resonatorFlow[0].size(), static_cast<size_t>(with.steps));
    EXPECT_GT(with.resonatorDissipated[0], 0.0);
}

TEST(LumpedResonator, TheResonanceFollowsThePhysicalParametersOfTheResonator)
{
    // Nothing places a notch: the dip is where sqrt(1 / (M C)) puts it. Doubling the cavity lowers it by sqrt(2);
    // halving the neck's length raises it by sqrt(2).
    const double dx = 2e-3;
    const auto dipOf = [&](double mass, double compliance) {
        Problem reference;
        reference.grid = duct(1200, dx);
        Problem loaded = reference;
        attach(loaded, 600, mass, 0.05 * std::sqrt(mass / compliance), compliance);
        const RunOutput without = pulse(reference, 300, 900, 0.06, 1200.0);
        const RunOutput with = pulse(loaded, 300, 900, 0.06, 1200.0);
        double best = 0.0, least = 1e9;
        for (double f = 300.0; f <= 1800.0; f += 4.0) {
            const double t = std::norm(component(with.probes[0].pressure, with.dt, f) / component(without.probes[0].pressure, without.dt, f));
            if (t < least) {
                least = t;
                best = f;
            }
        }
        return best;
    };
    const double mass = kRho * 0.012 / 0.002, compliance = 8e-4 / (kRho * kC * kC);
    const double f0 = 1.0 / (2.0 * kPi * std::sqrt(mass * compliance));
    const double base = dipOf(mass, compliance);
    EXPECT_NEAR(base, f0, 0.01 * f0);
    EXPECT_NEAR(dipOf(mass, 2.0 * compliance), f0 / std::sqrt(2.0), 0.01 * f0);
    EXPECT_NEAR(dipOf(0.5 * mass, compliance), f0 * std::sqrt(2.0), 0.015 * f0);
}

TEST(LumpedResonator, APeriodicArrayOpensTheHybridizationGapOfTheTransferMatrixModel)
{
    // Six resonators 60 mm apart. The reference multiplies duct and shunt matrices in (p, U): an independent
    // formulation in the frequency domain.
    const double dx = 2e-3, h = 2 * dx, spacing = 0.06;
    const double mass = kRho * 0.012 / 0.002, compliance = 8e-4 / (kRho * kC * kC);
    const double f0 = 1.0 / (2.0 * kPi * std::sqrt(mass * compliance));
    const double resistance = 0.03 * std::sqrt(mass / compliance);
    Problem reference;
    reference.grid = duct(1700, dx);
    Problem loaded = reference;
    for (int n = 0; n < 6; ++n)
        attach(loaded, 700 + n * 30, mass, resistance, compliance);
    const RunOutput without = pulse(reference, 300, 1300, 0.1, 1500.0);
    const RunOutput with = pulse(loaded, 300, 1300, 0.1, 1500.0);
    const double zd = kRho * kC / h;
    const auto expected = [&](double f) {
        const double k = 2.0 * kPi * f / kC;
        const Complex zb = branchImpedance(f, mass, resistance, compliance);
        // Shunt, then a length of duct: [[1, 0], [1/Zb, 1]] [[cos, j Zd sin], [j sin / Zd, cos]].
        const Complex c = std::cos(k * spacing), s = std::sin(k * spacing), j(0.0, 1.0);
        const std::array<Complex, 4> cell{c, j * zd * s, c / zb + j * s / zd, j * zd * s / zb + c};
        std::array<Complex, 4> m{1.0, 0.0, 0.0, 1.0};
        for (int n = 0; n < 6; ++n)
            m = {m[0] * cell[0] + m[1] * cell[2], m[0] * cell[1] + m[1] * cell[3], m[2] * cell[0] + m[3] * cell[2], m[2] * cell[1] + m[3] * cell[3]};
        return std::norm(2.0 / (m[0] + m[1] / zd + m[2] * zd + m[3]));
    };
    for (double f : {0.4 * f0, 0.7 * f0, 1.6 * f0, 2.2 * f0}) {
        const double measured = std::norm(component(with.probes[0].pressure, with.dt, f) / component(without.probes[0].pressure, without.dt, f));
        EXPECT_NEAR(measured, expected(f), 0.03) << f;
    }
    // Inside the gap that opens at the resonance the array transmits far less than one resonator.
    for (double f : {0.95 * f0, f0, 1.1 * f0}) {
        const double measured = std::norm(component(with.probes[0].pressure, with.dt, f) / component(without.probes[0].pressure, without.dt, f));
        EXPECT_LT(expected(f), 1e-3) << f;
        EXPECT_LT(measured, 3e-3) << f;
    }
}

TEST(LumpedResonator, FieldAndResonatorKeepTheirEnergyTogetherAndTheResistanceAccountsForTheRest)
{
    // A closed rigid box with one resonator, excited by a short pulse. Without resistance the sum of the
    // field's and the resonator's energy stays constant once the source has ended, while energy moves between
    // them; with resistance the dissipated energy makes up the difference.
    for (double lossFactor : {0.0, 0.2}) {
        GridSpec g;
        g.nx = 60;
        g.ny = 40;
        g.dx = 5e-3;
        g.materials = {CellMaterial{"air", kRho, kC, 0.0, false, false}};
        g.boundary.fill(BoundaryKind::Rigid);
        g.dt = 0.6 * stabilityLimit(g.dx, kC, 2);
        g.compute.threads = 1;
        auto created = FdtdSolver::create(g);
        ASSERT_TRUE(created) << created.message();
        std::unique_ptr<FdtdSolver> solver = created.take();
        const double mass = kRho * 0.02 / 0.005, compliance = 2e-3 / (kRho * kC * kC);
        ASSERT_TRUE(solver->addResonator({40, 25, 0, mass, lossFactor * std::sqrt(mass / compliance), compliance, "h"}).ok());
        Waveform w;
        w.kind = WaveformKind::Ricker;
        w.frequencyHz = 600.0;
        solver->addSource({10, 10, 0, 1.0, 0.0, w});
        const long sourceEnd = std::lround(4.0 / 600.0 / g.dt);
        for (long n = 0; n < sourceEnd; ++n)
            solver->step();
        const double start = solver->energy() + solver->resonatorEnergy(0) + solver->resonatorDissipated(0);
        ASSERT_GT(start, 0.0);
        double smallestShare = 1.0, largestShare = 0.0;
        for (long n = 0; n < 6000; ++n) {
            solver->step();
            const double total = solver->energy() + solver->resonatorEnergy(0) + solver->resonatorDissipated(0);
            // Conserved to rounding (summed over the grid) for the leapfrog pair without resistance; with resistance the dissipated energy is summed
            // with the mean flow of each step, second order in the time step.
            ASSERT_NEAR(total, start, (lossFactor == 0.0 ? 1e-7 : 1e-3) * start) << "step " << n << ", loss factor " << lossFactor;
            const double share = solver->resonatorEnergy(0) / start;
            smallestShare = std::min(smallestShare, share);
            largestShare = std::max(largestShare, share);
        }
        EXPECT_GT(largestShare, 0.002);  // the resonator takes energy from the field
        if (lossFactor == 0.0) {
            EXPECT_EQ(solver->resonatorDissipated(0), 0.0);
        } else {
            EXPECT_GT(solver->resonatorDissipated(0), 0.05 * start);
            EXPECT_LT(solver->energy(), 0.95 * start);
        }
    }
}

TEST(LumpedResonator, ResonatorsOfAUnitCellBecomeGridResonatorsWithTheirPhysicalValues)
{
    using namespace metastructure;
    // A chain of cells 60 mm long, each with a Helmholtz resonator: neck 4 mm^2, 6 mm effective length,
    // cavity 2 cm^3; the cells are 20 mm thick (the spacing of the resonators along the invariant direction).
    Assembly s;
    s.cell.lattice = Lattice::chain(0.06);
    s.cell.matrixMaterialId = "air";
    s.cell.thickness = 0.02;
    s.cell.resonators.push_back({"h", "helmholtz", Vec3(0.031, 0, 0), {{"cavityVolume", 2e-6}, {"neckArea", 4e-6}, {"neckLength", 0.006}, {"lossFactor", 0.04}}});
    s.counts = {4, 1, 1};
    s.origin = Vec3(0.4, 0.0, 0.0);
    GridSpec g = duct(600, 2e-3);
    acoustics::StructureMaterials materials;
    acoustics::StructureMaterial air;
    air.id = "air";
    air.name = "air";
    air.density = kRho;
    air.soundSpeed = kC;
    materials.byId.emplace("air", air);
    const auto resolved = s.resolve();
    ASSERT_TRUE(resolved);
    auto resonators = structureResonators(resolved.value(), materials, Vec3::Zero(), g);
    ASSERT_TRUE(resonators) << resonators.message();
    ASSERT_EQ(resonators.value().size(), 4u);
    const GridResonator& r = resonators.value()[1];
    EXPECT_EQ(r.i, 245);  // x = 0.4 + 0.06 + 0.031 m on a 2 mm grid
    EXPECT_EQ(r.j, 0);
    // Per metre of depth: M' = M t, C' = C / t with M = rho l / S and C = V / (rho c^2).
    EXPECT_NEAR(r.acousticMass, kRho * 0.006 / 4e-6 * 0.02, 1e-9 * r.acousticMass);
    EXPECT_NEAR(r.compliance, 2e-6 / (kRho * kC * kC) / 0.02, 1e-9 * r.compliance);
    EXPECT_NEAR(r.naturalFrequencyHz(), kC / (2.0 * kPi) * std::sqrt(4e-6 / (2e-6 * 0.006)), 1e-6);
    EXPECT_NEAR(r.resistance, 0.04 * std::sqrt(r.acousticMass / r.compliance), 1e-9 * r.resistance);
    // A piston on a spring: M = m / S^2, C = S^2 / k, R = d / S^2.
    Assembly piston = s;
    piston.cell.resonators = {{"m", "mass-spring", Vec3(0.03, 0, 0), {{"mass", 2e-4}, {"stiffness", 900.0}, {"damping", 0.01}, {"area", 1e-4}}}};
    resonators = structureResonators(piston.resolve().value(), materials, Vec3::Zero(), g);
    ASSERT_TRUE(resonators) << resonators.message();
    EXPECT_NEAR(resonators.value()[0].acousticMass, 2e-4 / 1e-8 * 0.02, 1e-6);
    EXPECT_NEAR(resonators.value()[0].compliance, 1e-8 / 900.0 / 0.02, 1e-18);
    EXPECT_NEAR(resonators.value()[0].naturalFrequencyHz(), std::sqrt(900.0 / 2e-4) / (2.0 * kPi), 1e-6);
    // What cannot be coupled is refused with the reason.
    Assembly noArea = piston;
    noArea.cell.resonators[0].parameters.erase("area");
    EXPECT_FALSE(structureResonators(noArea.resolve().value(), materials, Vec3::Zero(), g));
    Assembly branch = s;
    branch.cell.resonators = {{"b", "side-branch", Vec3(0.03, 0, 0), {{"length", 0.1}, {"area", 1e-4}}}};
    auto refused = structureResonators(branch.resolve().value(), materials, Vec3::Zero(), g);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("geometry"), std::string::npos);
    Assembly flat = s;
    flat.cell.thickness = 0.0;
    refused = structureResonators(flat.resolve().value(), materials, Vec3::Zero(), g);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("thickness"), std::string::npos);
}

TEST(LumpedResonator, WhatTheSchemeCannotFollowIsRefused)
{
    GridSpec g = duct(200, 2e-3);
    g.materials.push_back(CellMaterial{"rigid", 0.0, 0.0, 0.0, true, false});
    g.cellMaterial.assign(g.interiorCells(), 0);
    g.cellMaterial[g.interiorIndex(50, 0, 0)] = 1;
    auto created = FdtdSolver::create(g);
    ASSERT_TRUE(created);
    std::unique_ptr<FdtdSolver> solver = created.take();
    const double mass = kRho * 0.012 / 0.002, compliance = 8e-4 / (kRho * kC * kC);
    EXPECT_TRUE(solver->addResonator({100, 0, 0, mass, 0.0, compliance, "ok"}).ok());
    EXPECT_FALSE(solver->addResonator({50, 0, 0, mass, 0.0, compliance, "in a wall"}).ok());
    EXPECT_FALSE(solver->addResonator({300, 0, 0, mass, 0.0, compliance, "outside"}).ok());
    EXPECT_FALSE(solver->addResonator({100, 0, 0, 0.0, 0.0, compliance, "massless"}).ok());
    EXPECT_FALSE(solver->addResonator({100, 0, 0, mass, -1.0, compliance, "active"}).ok());
    // An acoustic mass far too small for the cell: the pair would oscillate faster than the time step resolves.
    const Status tooLight = solver->addResonator({100, 0, 0, 1e-4 * mass, 0.0, compliance, "light"});
    ASSERT_FALSE(tooLight.ok());
    EXPECT_NE(tooLight.message().find("time step"), std::string::npos);
    EXPECT_EQ(solver->resonatorCount(), 1u);
    // The run reports the same refusals.
    Problem problem;
    problem.grid = g;
    problem.steps = 10;
    problem.resonators.push_back({50, 0, 0, mass, 0.0, compliance, "in a wall"});
    RunOutput out;
    EXPECT_EQ(run(problem, out).kind, RunEnd::Kind::Invalid);
}
