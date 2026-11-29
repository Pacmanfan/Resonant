// The Living Wave Engine (RES-LWE-001..012): the LWE-1 reference study, the
// recording it needs from the full-wave solver (snapshot stride, per-cell
// field statistics, a fixed cell size), the measurements read from a run and
// the comparison of two configurations.
//
// The solver is checked here in three dimensions against an exact solution
// that shares no code with it: the spherical-harmonic series of a monopole
// outside a sphere of concentric fluid layers.
#include "acoustics/Components.h"
#include "acoustics/Settings.h"
#include "fdtd/WaveExperiment.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <filesystem>

using namespace resonant;
using namespace resonant::fdtd;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::unique_ptr<Project> lwe1()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "living_wave_engine" / "lwe-1.resonant");
    EXPECT_TRUE(loaded.ok()) << loaded.message();
    if (!loaded.ok())
        return nullptr;
    EXPECT_TRUE(loaded.value().warnings.empty());
    return std::move(loaded.value().project);
}

// The tests run the experiment at a fifth of its frequency: the same
// geometry, a sphere 1.2 wavelengths across instead of 5.8, about 1/600 of
// the work. It is a different physical case and is only used where the
// statement tested does not depend on the frequency.
const WaveRunOptions kFifth{0.2};

// --- the exact reference --------------------------------------------------------------------
//
// A monopole of amplitude A at 1 m at (-d, 0, 0) outside a sphere of concentric
// fluid layers centred at the origin; the pressure at (x, 0, 0), |x| > R, with
// the e^{+jwt} convention (outgoing waves are h_l^(2)).
//
// In each layer p_l = a j_l(k r) + b y_l(k r); pressure and normal velocity
// (p'/rho) are continuous at each interface; outside, the incident wave's
// expansion -j k A (2l+1) h_l^(2)(k d) j_l(k r) P_l plus the scattered
// S_l h_l^(2)(k r) P_l.
struct Layer {
    double radius, density, speed;  // outer radius; innermost first
};

std::complex<double> layeredSphereOnAxis(const std::vector<Layer>& layers, double rho0, double c0, double f, double A, double d, double x)
{
    using C = std::complex<double>;
    const C j(0.0, 1.0);
    const double w = 2.0 * kPi * f, k0 = w / c0, R = layers.back().radius;
    const auto jl = [](int l, double z) { return std::sph_bessel(static_cast<unsigned>(l), z); };
    const auto yl = [](int l, double z) { return std::sph_neumann(static_cast<unsigned>(l), z); };
    const auto dj = [&](int l, double z) { return l == 0 ? -jl(1, z) : jl(l - 1, z) - (l + 1) / z * jl(l, z); };
    const auto dy = [&](int l, double z) { return l == 0 ? -yl(1, z) : yl(l - 1, z) - (l + 1) / z * yl(l, z); };
    const double r = std::abs(x), cosine = x < 0.0 ? 1.0 : -1.0;  // the angle is measured from the source's direction
    const double distance = std::abs(x + d);
    C total = A * std::exp(-j * k0 * distance) / distance;
    const int orders = static_cast<int>(k0 * R * 1.5) + 12;
    for (int l = 0; l <= orders; ++l) {
        double a = 1.0, b = 0.0, p = 0.0, u = 0.0;
        for (size_t m = 0; m < layers.size(); ++m) {
            const double k = w / layers[m].speed, z = k * layers[m].radius;
            p = a * jl(l, z) + b * yl(l, z);
            u = k / layers[m].density * (a * dj(l, z) + b * dy(l, z));
            if (m + 1 < layers.size()) {
                const double k2 = w / layers[m + 1].speed, z2 = k2 * layers[m].radius, g = k2 / layers[m + 1].density;
                const double J = jl(l, z2), Y = yl(l, z2), DJ = g * dj(l, z2), DY = g * dy(l, z2), det = J * DY - Y * DJ;
                a = (p * DY - Y * u) / det;
                b = (J * u - p * DJ) / det;
            }
        }
        const double z = k0 * R, g0 = k0 / rho0;
        const C h(jl(l, z), -yl(l, z)), dh(dj(l, z), -dy(l, z));
        const C hd(jl(l, k0 * d), -yl(l, k0 * d));
        const C incident = -j * k0 * A * static_cast<double>(2 * l + 1) * hd;
        const double q = u / p;
        const C scattered = incident * (q * jl(l, z) - g0 * dj(l, z)) / (g0 * dh - q * h);
        total += scattered * C(jl(l, k0 * r), -yl(l, k0 * r)) * std::legendre(static_cast<unsigned>(l), cosine);
    }
    return total;
}

// The reference configuration at the tests' scale, calculated once for the tests that read it.
std::shared_ptr<const FdtdResult> referenceRun(const Project& project, const WaveExperiment& e)
{
    static std::shared_ptr<const FdtdResult> run;
    if (!run) {
        auto result = runConfiguration(project, e, "reference", kFifth);
        EXPECT_TRUE(result.ok()) << result.message();
        if (result.ok())
            run = result.value();
    }
    return run;
}

// A synthetic run: only the records the metrics read.
FdtdResult syntheticRun(int n, double dx)
{
    FdtdResult r;
    r.plan.dimensions = 3;
    r.plan.nx = r.plan.ny = r.plan.nz = n;
    r.plan.dx = dx;
    r.plan.frame.origin = Vec3::Zero();
    r.plan.frame.axisU = Vec3::UnitX() * dx * (n - 1);
    r.plan.frame.axisV = Vec3::UnitY() * dx * (n - 1);
    r.plan.frame.axisW = Vec3::UnitZ() * dx * (n - 1);
    r.plan.frame.nu = r.plan.frame.nv = r.plan.frame.nw = n;
    r.medium.density = 1.2;
    r.medium.soundSpeed = 340.0;
    r.output.peakMap.assign(static_cast<size_t>(n) * n * n, 0.0f);
    r.output.exposure.assign(static_cast<size_t>(n) * n * n, 0.0f);
    return r;
}

}  // namespace

// --- the solver's recording -------------------------------------------------------------------

TEST(FdtdRecording, StrideSnapshotsAndFieldStatisticsFollowTheField)
{
    GridSpec grid;
    grid.nx = 21;
    grid.ny = 17;
    grid.nz = 13;
    grid.dx = 1e-3;
    grid.pmlCells = 6;
    grid.dt = 0.9 * stabilityLimit(grid.dx, 343.0, 3);
    Problem problem;
    problem.grid = grid;
    Waveform burst;
    burst.kind = WaveformKind::ToneBurst;
    burst.frequencyHz = 30000.0;
    burst.cycles = 3.0;
    problem.sources.push_back({4, 8, 6, 1.0, 0.0, burst});
    problem.probes.push_back({Id::generate(), "probe", Vec3::Zero(), 14, 9, 7});
    problem.steps = 160;
    problem.recording.snapshotCount = 16;
    problem.recording.fieldStatistics = true;

    RunOutput full, coarse;
    ASSERT_EQ(run(problem, full).kind, RunEnd::Kind::Completed);
    problem.recording.snapshotStride = 3;
    ASSERT_EQ(run(problem, coarse).kind, RunEnd::Kind::Completed);

    // The stride changes what is kept of a snapshot, nothing else.
    EXPECT_EQ(full.snapshotCells, (std::array<int, 3>{21, 17, 13}));
    EXPECT_EQ(coarse.snapshotCells, (std::array<int, 3>{7, 6, 5}));
    ASSERT_EQ(coarse.snapshots.size(), full.snapshots.size());
    EXPECT_EQ(coarse.snapshotTimes, full.snapshotTimes);
    for (size_t s = 0; s < full.snapshots.size(); ++s) {
        ASSERT_EQ(coarse.snapshots[s].size(), 7u * 6u * 5u);
        for (int c = 0; c < 5; ++c)
            for (int b = 0; b < 6; ++b)
                for (int a = 0; a < 7; ++a)
                    ASSERT_EQ(coarse.snapshots[s][static_cast<size_t>(a + 7 * (b + 6 * c))], full.snapshots[s][grid.interiorIndex(3 * a, 3 * b, 3 * c)]);
    }
    EXPECT_EQ(coarse.peakMap, full.peakMap);
    EXPECT_EQ(coarse.exposure, full.exposure);
    EXPECT_EQ(coarse.probes.front().pressure, full.probes.front().pressure);
    // Snapshots are in time order, the last one at the end.
    for (size_t s = 1; s < full.snapshotTimes.size(); ++s)
        EXPECT_GT(full.snapshotTimes[s], full.snapshotTimes[s - 1]);
    EXPECT_NEAR(full.snapshotTimes.back(), 160 * grid.dt, 1e-15);

    // The statistics are those of every time step: at the probe's cell they
    // equal what its recording gives.
    const std::vector<double>& p = full.probes.front().pressure;
    double largest = 0.0, integral = 0.0;
    for (const double value : p) {
        largest = std::max(largest, std::abs(value));
        integral += value * value * grid.dt;
    }
    ASSERT_GT(largest, 0.0);
    const size_t cell = grid.interiorIndex(14, 9, 7);
    EXPECT_NEAR(full.peakMap[cell], largest, 1e-6 * largest);
    EXPECT_NEAR(full.exposure[cell], integral, 1e-6 * integral);
    // No snapshot shows more than the peak map.
    for (const auto& snapshot : full.snapshots)
        for (size_t c = 0; c < snapshot.size(); ++c)
            ASSERT_LE(std::abs(snapshot[c]), full.peakMap[c] * (1.0f + 1e-6f) + 1e-30f);

    problem.recording.snapshotStride = 0;
    RunOutput refused;
    EXPECT_EQ(run(problem, refused).kind, RunEnd::Kind::Invalid);
}

TEST(FdtdSettings, TheNewRecordingSettingsAreStoredAndAFixedCellSizeSetsTheGrid)
{
    FdtdSettings s;
    s.snapshotStride = 3;
    s.fieldStatistics = true;
    s.cellSize = 0.5e-3;
    auto back = fdtdSettingsFromJson(toJson(s));
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value(), s);
    // Projects that do not use them are written as before (and older ones read as before).
    const nlohmann::json plain = toJson(FdtdSettings{});
    EXPECT_FALSE(plain.contains("snapshotStride"));
    EXPECT_FALSE(plain.contains("fieldStatistics"));
    EXPECT_FALSE(plain.contains("cellSize"));
    EXPECT_EQ(fdtdSettingsFromJson(plain).value(), FdtdSettings{});
    s.snapshotStride = 0;
    EXPECT_FALSE(s.validate().ok());

    auto project = lwe1();
    ASSERT_TRUE(project);
    const SceneObject* region = experimentObject(*project, "lwe-region");
    ASSERT_TRUE(region);
    const acoustics::Medium medium = acoustics::settingsOf(*project).medium;
    FdtdSettings settings = fdtdSettingsOf(*project);
    settings.cellSize = 0.6e-3;
    const Prepared fixed = prepare(*project, region->id(), medium, settings);
    ASSERT_TRUE(fixed.plan.allowed) << fixed.plan.refusal;
    EXPECT_DOUBLE_EQ(fixed.plan.dx, 0.6e-3);
    // The plan reports what that size resolves: the slowest layer at the burst's highest frequency.
    EXPECT_NEAR(fixed.plan.pointsPerWavelength, fixed.plan.slowestSpeed / fixed.plan.highestFrequency / 0.6e-3, 1e-9);
    EXPECT_FALSE(fixed.plan.warnings.empty());  // 7.6 cells per wavelength: said to be coarse
    settings.cellSize = 2e-3;
    const Prepared coarse = prepare(*project, region->id(), medium, settings);
    EXPECT_FALSE(coarse.plan.allowed);
    EXPECT_NE(coarse.plan.refusal.find("at least 4"), std::string::npos) << coarse.plan.refusal;
}

// --- the measurements, on fields whose answers are known ------------------------------------------

TEST(TransientMetrics, WidthConcentrationAndSidelobesOfKnownFields)
{
    const int n = 61;
    const double dx = 1e-3, sigma = 4e-3;
    FdtdResult r = syntheticRun(n, dx);
    const Vec3 centre(30e-3, 30e-3, 30e-3);
    // A Gaussian spot of 50 Pa with a ring of 10 Pa (-14 dB) at 16 mm in the plane x = const.
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const Vec3 x = Vec3(i, j, k) * dx - centre;
                const double rho = std::hypot(x.y(), x.z());
                const double spot = 50.0 * std::exp(-x.squaredNorm() / (2.0 * sigma * sigma));
                const double ring = 10.0 * std::exp(-(x.x() * x.x() + (rho - 16e-3) * (rho - 16e-3)) / (2.0 * 2e-3 * 2e-3));
                const size_t c = static_cast<size_t>(i) + static_cast<size_t>(n) * (static_cast<size_t>(j) + static_cast<size_t>(n) * static_cast<size_t>(k));
                r.output.peakMap[c] = static_cast<float>(spot + ring);
                r.output.exposure[c] = static_cast<float>(spot * spot * 1e-4);
            }
    r.output.energyTimes = {0.0, 1.0, 2.0, 3.0, 4.0};
    r.output.energy = {0.0, 2.0, 1.5, 1.0, 0.5};  // rising and falling while the source runs (until t = 1.5)
    MetricsRequest request;
    request.target = centre + Vec3(2e-3, 0.0, 0.0);
    request.targetRadius = 5e-3;
    request.sources = {Vec3(0.0, 30e-3, 30e-3)};
    request.sourceExclusion = 10e-3;
    request.sourceEnd = 1.5;
    const TransientMetrics m = transientMetrics(r, request);
    ASSERT_TRUE(m.valid) << m.problem;
    EXPECT_NEAR(m.peak, 50.0, 0.01);
    EXPECT_NEAR((m.peakPoint - centre).norm(), 0.0, 1e-9);
    EXPECT_NEAR(m.peakToTarget, 2e-3, 1e-9);
    const double fwhm = 2.0 * sigma * std::sqrt(2.0 * std::log(2.0));
    EXPECT_NEAR(m.focalWidth[0], fwhm, 0.02 * fwhm);
    EXPECT_NEAR(m.focalWidth[1], fwhm, 0.02 * fwhm);
    EXPECT_NEAR(m.focalWidth[2], fwhm, 0.02 * fwhm);
    ASSERT_TRUE(m.hasSidelobe);
    EXPECT_NEAR(m.sidelobeLevel, 20.0 * std::log10(10.0 / 50.0), 0.6);
    EXPECT_NEAR(m.sidelobeRadius, 16e-3, 1.01e-3);
    EXPECT_EQ(m.planeAxis, 0);  // the source-target line runs along x
    // The exposure is a Gaussian of variance sigma^2 / 2 in the plane 2 mm from its centre: the share within 5 mm.
    EXPECT_NEAR(m.concentration, 1.0 - std::exp(-25e-6 / (sigma * sigma)), 0.02);
    EXPECT_NEAR(m.targetAreaShare, kPi * 25.0 / (61.0 * 61.0), 0.002);
    EXPECT_GT(m.targetPeak, 0.95 * 50.0 * std::exp(-4e-6 / (2.0 * sigma * sigma)));
    EXPECT_LT(m.targetMeanPeak, m.targetPeak);
    EXPECT_NEAR(m.targetFluence, m.targetMeanExposure / (1.2 * 340.0), 1e-12);
    // Energy: the maximum, what is left, and no growth after it.
    EXPECT_DOUBLE_EQ(m.energyPeak, 2.0);
    EXPECT_DOUBLE_EQ(m.energyFinalFraction, 0.25);
    EXPECT_DOUBLE_EQ(m.energyGrowth, 0.0);
    r.output.energy = {0.0, 2.0, 1.5, 1.0, 1.5};
    EXPECT_DOUBLE_EQ(transientMetrics(r, request).energyGrowth, 0.25);
    r.output.energy = {0.0, 1.0, 2.0, 1.0, 0.5};  // a rise before the source has stopped is not a residual
    EXPECT_DOUBLE_EQ(transientMetrics(r, request).energyGrowth, 0.0);

    // The observation region and the source exclusion restrict where the peak is searched, never the target.
    request.observationHalfSpace = true;
    request.observationOrigin = centre + Vec3(10e-3, 0.0, 0.0);
    request.observationNormal = Vec3::UnitX();
    const TransientMetrics beyond = transientMetrics(r, request);
    EXPECT_NEAR(beyond.peakPoint.x(), 40e-3, 1e-9);
    EXPECT_NEAR(beyond.targetPeak, m.targetPeak, 1e-12);

    // Without the statistics there is nothing to measure, and it says so.
    r.output.peakMap.clear();
    const TransientMetrics none = transientMetrics(r, request);
    EXPECT_FALSE(none.valid);
    EXPECT_NE(none.problem.find("field statistics"), std::string::npos);
    EXPECT_FALSE(toJson(none)["valid"].get<bool>());
}

// --- the solver in three dimensions against an exact solution ------------------------------------------

TEST(FdtdPropagation3D, AMonopoleBehindALayeredSphereMatchesTheExactSeries)
{
    // A sphere one wavelength in radius, of three layers following the
    // Luneburg profile of LWE-1 (density n^2 rho0, speed c0 / n), a monopole
    // two radii from its centre; the steady-state amplitude on the axis.
    const double c0 = 343.0, rho0 = 1.204, f = 40000.0, wavelength = c0 / f;
    const double R = wavelength, margin = 0.8 * wavelength;
    const int shells = 3;
    std::vector<Layer> layers;
    std::vector<CellMaterial> materials{CellMaterial{"air", rho0, c0, 0.0, false, false}};
    for (int s = 0; s < shells; ++s) {
        const double mid = (s + 0.5) / shells, n = std::sqrt(2.0 - mid * mid);
        layers.push_back({(s + 1) * R / shells, rho0 * n * n, c0 / n});
        materials.push_back(CellMaterial{"layer", rho0 * n * n, c0 / n, 0.0, false, false});
    }
    GridSpec g;
    g.dx = c0 / std::sqrt(2.0) / f / 10.0;  // ten cells per wavelength in the slowest layer
    g.nx = static_cast<int>(std::lround((4.0 * R + 2.0 * margin) / g.dx));
    g.ny = static_cast<int>(std::lround((2.0 * R + 2.0 * margin) / g.dx)) | 1;
    g.nz = g.ny;
    g.pmlCells = 12;
    g.dt = 0.95 * stabilityLimit(g.dx, c0, 3);
    g.materials = materials;
    const int ci = g.nx / 2, cj = g.ny / 2;
    const int si = ci - static_cast<int>(std::lround(2.0 * R / g.dx));
    const double d = (ci - si) * g.dx;
    g.cellMaterial.assign(g.interiorCells(), 0);
    for (int k = 0; k < g.nz; ++k)
        for (int j = 0; j < g.ny; ++j)
            for (int i = 0; i < g.nx; ++i) {
                const double r = g.dx * std::sqrt(static_cast<double>((i - ci) * (i - ci) + (j - cj) * (j - cj) + (k - cj) * (k - cj)));
                if (r < R)
                    g.cellMaterial[g.interiorIndex(i, j, k)] = static_cast<std::uint8_t>(1 + std::min(shells - 1, static_cast<int>(r / R * shells)));
            }
    Problem problem;
    problem.grid = g;
    Waveform tone;
    tone.kind = WaveformKind::Continuous;
    tone.frequencyHz = f;
    tone.rampCycles = 4.0;
    problem.sources.push_back({si, cj, cj, 4.0 * kPi / rho0, 0.0, tone});  // 1 Pa at 1 m
    problem.steps = std::lround((4.0 / f + 2.5 * g.nx * g.dx / (c0 / 1.3) + 8.0 / f) / g.dt);
    problem.recording.snapshotCount = 0;
    problem.recording.harmonicFrequencyHz = f;
    problem.recording.harmonicPeriods = 8.0;
    RunOutput out;
    ASSERT_EQ(run(problem, out).kind, RunEnd::Kind::Completed);

    // Behind the sphere, where it has focused the wave (the incident wave alone would give 1/(d + x)).
    double worst = 0.0, gain = 0.0;
    for (int i = ci + static_cast<int>(std::ceil(R / g.dx)) + 2; i < g.nx - 2; i += 3) {
        const double x = (i - ci) * g.dx;
        const double exact = std::abs(layeredSphereOnAxis(layers, rho0, c0, f, 1.0, d, x));
        const double computed = std::abs(out.harmonic[g.interiorIndex(i, cj, cj)]);
        worst = std::max(worst, std::abs(computed - exact) / exact);
        gain = std::max(gain, exact * (d + x));
    }
    // 2.6 % at this resolution (the sphere in steps of one cell, the scheme's dispersion); 5 % allowed.
    EXPECT_LT(worst, 0.05);
    EXPECT_GT(gain, 3.0);  // the reference itself shows the focusing (3.8 times the free field): this is not a free-field check
    // In front of it, the incident and reflected waves.
    for (int i = si + 4; i < ci - static_cast<int>(std::ceil(R / g.dx)) - 1; i += 4) {
        const double x = (i - ci) * g.dx;
        const double exact = std::abs(layeredSphereOnAxis(layers, rho0, c0, f, 1.0, d, x));
        EXPECT_NEAR(std::abs(out.harmonic[g.interiorIndex(i, cj, cj)]), exact, 0.03 * exact) << x;
    }
}

// --- the reference study ------------------------------------------------------------------------------

TEST(LivingWaveEngine, TheReferenceStudyDefinesItsExperimentAndItsMaterialsFollowTheStatedProfile)
{
    auto project = lwe1();
    ASSERT_TRUE(project);
    auto parsed = waveExperimentOf(*project);
    ASSERT_TRUE(parsed.ok()) << parsed.message();
    const WaveExperiment& e = parsed.value();
    EXPECT_EQ(e.id, "LWE-1");
    ASSERT_EQ(e.configurations.size(), 2u);
    ASSERT_TRUE(e.find("reference"));
    ASSERT_TRUE(e.find("engineered"));
    EXPECT_FALSE(e.fidelity.empty());
    EXPECT_GT(e.cellsPerWavelength, 9.9);

    const acoustics::Medium medium = acoustics::settingsOf(*project).medium;
    const double R = e.structureRadius;
    // Ten layers, n = sqrt(2 - (r/R)^2) at each layer's mid radius; density n^2 rho0, speed c0 / n.
    const SceneObject* lens = experimentObject(*project, "lwe-graded");
    ASSERT_TRUE(lens);
    ASSERT_EQ(lens->children().size(), 10u);
    double mass = 0.0, previous = R * 1.0001;
    for (const auto& child : lens->children()) {
        const double outer = child->state.geometry->parameter("radius");
        EXPECT_LT(outer, previous);  // outermost first: the inner layers overwrite the outer ones on the grid
        previous = outer;
        const double inner = outer - R / 10.0, mid = (outer - R / 20.0) / R, n = std::sqrt(2.0 - mid * mid);
        const Material* material = project->materials.find(child->state.materialId);
        ASSERT_TRUE(material);
        const double density = material->property(PhysicsDomain::Acoustic, "density")->value;
        const double speed = material->property(PhysicsDomain::Acoustic, "soundSpeed")->value;
        EXPECT_NEAR(speed, medium.soundSpeed / n, 1e-4);
        EXPECT_NEAR(density, medium.density * n * n, 1e-4);
        EXPECT_EQ(material->property(PhysicsDomain::Acoustic, "density")->provenance, Provenance::Theoretical);
        mass += density * 4.0 / 3.0 * kPi * (outer * outer * outer - inner * inner * inner);
    }
    // The reference sphere is one material with the same mass (the mean of n^2 over a Luneburg sphere is 7/5).
    const SceneObject* uniform = experimentObject(*project, "lwe-uniform");
    ASSERT_TRUE(uniform);
    EXPECT_FALSE(uniform->state.visible);
    const double uniformDensity = project->materials.find(uniform->state.materialId)->property(PhysicsDomain::Acoustic, "density")->value;
    EXPECT_NEAR(uniformDensity, 1.4 * medium.density, 1e-4);
    EXPECT_NEAR(uniformDensity * 4.0 / 3.0 * kPi * R * R * R, mass, 0.005 * mass);  // ten layers sampled at their mid radii: 0.3 % heavier

    // The design target is the paraxial image: 1/s + 1/s' = 1/R.
    auto request = metricsRequestOf(*project, e);
    ASSERT_TRUE(request.ok());
    const double s = -request.value().sources.front().x(), image = request.value().target.x();
    EXPECT_NEAR(1.0 / s + 1.0 / image, 1.0 / R, 1e-9);
    EXPECT_TRUE(request.value().observationHalfSpace);

    // A configuration naming a missing object is refused with its name.
    project->extensions[kWaveExperimentKey]["configurations"][0]["show"] = {"no-such-object"};
    auto broken = waveExperimentOf(*project);
    ASSERT_FALSE(broken.ok());
    EXPECT_NE(broken.message().find("no-such-object"), std::string::npos);
    project->extensions.erase(kWaveExperimentKey);
    EXPECT_FALSE(waveExperimentOf(*project).ok());
}

TEST(LivingWaveEngine, BothConfigurationsShareOneGridAreReproducibleAndPassive)
{
    auto project = lwe1();
    ASSERT_TRUE(project);
    const WaveExperiment e = waveExperimentOf(*project).value();
    const nlohmann::json before = serializeProject(*project);

    // At full scale the plan is the one the documentation states; nothing is run here.
    auto full = prepareConfiguration(*project, e, "engineered");
    ASSERT_TRUE(full.ok()) << full.message();
    EXPECT_NEAR(full.value().prepared.plan.pointsPerWavelength, 10.0, 1e-9);
    EXPECT_NEAR(full.value().prepared.plan.duration, e.travelTime + 6.0 / 40000.0, 1e-12);
    EXPECT_GT(full.value().prepared.plan.materialCells, 600000u);
    auto fullReference = prepareConfiguration(*project, e, "reference");
    ASSERT_TRUE(fullReference.ok());
    EXPECT_EQ(fullReference.value().prepared.plan.dx, full.value().prepared.plan.dx);  // although its slowest material is faster
    EXPECT_EQ(fullReference.value().prepared.plan.steps, full.value().prepared.plan.steps);

    const auto reference = referenceRun(*project, e);
    auto engineered = runConfiguration(*project, e, "engineered", kFifth);
    ASSERT_TRUE(reference);
    ASSERT_TRUE(engineered.ok()) << engineered.message();
    EXPECT_EQ(serializeProject(*project), before);  // running a configuration does not touch the project
    const FdtdResult& a = *reference;
    const FdtdResult& b = *engineered.value();

    EXPECT_EQ(comparability(a, b), "");
    EXPECT_NE(a.materialMap, b.materialMap);
    EXPECT_EQ(a.metadata.configuration["configuration"], "reference");
    EXPECT_DOUBLE_EQ(b.metadata.configuration["sourceFrequencyHz"].get<double>(), 8000.0);
    EXPECT_EQ(b.output.snapshotStride, 3);
    EXPECT_EQ(b.output.snapshots.size(), static_cast<size_t>(std::min<long>(320, b.output.steps)));  // never more than one per time step
    EXPECT_EQ(b.output.snapshots.front().size(), static_cast<size_t>(b.output.snapshotCells[0]) * b.output.snapshotCells[1] * b.output.snapshotCells[2]);
    EXPECT_EQ(b.snapshotFrame().nu, b.output.snapshotCells[0]);
    // The display frame starts at the same cell centre and spans the cells it samples.
    EXPECT_NEAR((b.snapshotFrame().origin - b.plan.frame.origin).norm(), 0.0, 1e-15);
    EXPECT_NEAR(b.snapshotFrame().axisU.norm(), 3.0 * b.plan.dx * (b.output.snapshotCells[0] - 1), 1e-12);

    // Reproducible to the last bit (shown on a smaller case: an eighth of the frequency, twice).
    {
        auto first = runConfiguration(*project, e, "engineered", WaveRunOptions{0.125});
        auto second = runConfiguration(*project, e, "engineered", WaveRunOptions{0.125});
        ASSERT_TRUE(first.ok()) << first.message();
        ASSERT_TRUE(second.ok());
        EXPECT_EQ(second.value()->output.peakMap, first.value()->output.peakMap);
        EXPECT_EQ(second.value()->output.exposure, first.value()->output.exposure);
        EXPECT_EQ(second.value()->output.snapshots.back(), first.value()->output.snapshots.back());
        EXPECT_EQ(second.value()->output.probes.back().pressure, first.value()->output.probes.back().pressure);
    }

    const MetricsRequest request = metricsRequestOf(*project, e).value();
    const TransientMetrics ma = transientMetrics(a, request), mb = transientMetrics(b, request);
    ASSERT_TRUE(ma.valid) << ma.problem;
    ASSERT_TRUE(mb.valid) << mb.problem;
    // Passive, lossless materials: the energy never grows after the source has stopped, and it leaves through the boundaries.
    EXPECT_LT(ma.energyGrowth, 1e-9);
    EXPECT_LT(mb.energyGrowth, 1e-9);
    EXPECT_LT(mb.energyFinalFraction, 0.01);
    // The source injects the same energy into both until the wave has met the sphere (the two differ only inside it).
    EXPECT_NEAR(ma.energyPeak, mb.energyPeak, 0.05 * mb.energyPeak);
    // The peak is searched behind the centre plane and outside the source's own field.
    EXPECT_GE(mb.peakPoint.x(), -1e-9);
    const nlohmann::json comparison = compareMetrics(ma, mb);
    EXPECT_TRUE(comparison.contains("ratios"));
    EXPECT_NEAR(comparison["ratios"]["peak"].get<double>(), mb.peak / ma.peak, 1e-12);
    EXPECT_NE(comparison["note"].get<std::string>().find("plane-wave estimates"), std::string::npos);

    // A different signal, or another grid, is not comparable, and says why.
    FdtdResult other = b;
    other.settings.waveform.cycles = 3.0;
    EXPECT_EQ(comparability(a, other), "the source signals differ");
    other = b;
    other.plan.dx *= 2.0;
    EXPECT_EQ(comparability(a, other), "the grids differ");
}

TEST(LivingWaveEngine, TheBaselinesBehaveAsPhysicsSays)
{
    auto project = lwe1();
    ASSERT_TRUE(project);
    WaveExperiment e = waveExperimentOf(*project).value();
    const acoustics::Medium medium = acoustics::settingsOf(*project).medium;

    // (1) Nothing in the way: the burst spreads as A/r. A third configuration that shows neither sphere.
    WaveConfiguration empty;
    empty.id = "empty";
    empty.hide = {"lwe-graded", "lwe-uniform"};
    e.configurations.push_back(empty);
    auto free = runConfiguration(*project, e, "empty", kFifth);
    ASSERT_TRUE(free.ok()) << free.message();
    const FdtdResult& f = *free.value();
    EXPECT_EQ(f.plan.materialCells, 0u);
    const Vec3 source = metricsRequestOf(*project, e).value().sources.front();
    int checked = 0;
    for (int i = 0; i < f.plan.nx; i += 4) {
        const Vec3 x = f.plan.frame.point(i, f.plan.ny / 2, f.plan.nz / 2);
        const double r = (x - source).norm();
        if (r < 0.02)
            continue;
        // The monopole sits in one cell, up to 0.87 cells from the emitter's position.
        EXPECT_NEAR(f.output.peakMap[f.plan.frame.index(i, f.plan.ny / 2, f.plan.nz / 2)], 1.0 / r, 0.04 / r + 0.87 * f.plan.dx / (r * r)) << r;
        ++checked;
    }
    EXPECT_GT(checked, 8);

    // (2) A sphere made of the surrounding medium changes nothing at all.
    {
        auto loaded = deserializeProject(serializeProject(*project));
        ASSERT_TRUE(loaded.ok());
        Project& copy = *loaded.value().project;
        const SceneObject* uniform = experimentObject(copy, "lwe-uniform");
        Material* air = copy.materials.findMutable(uniform->state.materialId);
        ASSERT_TRUE(air);
        ASSERT_TRUE(air->setProperty(PhysicsDomain::Acoustic, "density", PropertyValue{medium.density, Provenance::Illustrative, "test"}).ok());
        ASSERT_TRUE(air->setProperty(PhysicsDomain::Acoustic, "soundSpeed", PropertyValue{medium.soundSpeed, Provenance::Illustrative, "test"}).ok());
        auto same = runConfiguration(copy, e, "reference", kFifth);
        ASSERT_TRUE(same.ok()) << same.message();
        EXPECT_GT(same.value()->plan.materialCells, 0u);
        double worst = 0.0;
        for (size_t c = 0; c < f.output.peakMap.size(); ++c)
            worst = std::max(worst, static_cast<double>(std::abs(same.value()->output.peakMap[c] - f.output.peakMap[c])));
        EXPECT_LT(worst, 1e-9);
    }

    // (3) A slower material delays the wave: on the axis behind the uniform sphere the burst arrives later
    // than in free field by the extra travel time through it, (n - 1) 2R / c0.
    const auto reference = referenceRun(*project, e);
    ASSERT_TRUE(reference);
    const auto exitTrace = [](const FdtdResult& r) -> const std::vector<double>& {
        for (const ProbeTrace& p : r.output.probes)
            if (p.objectId == Id("lwe-probe-exit"))
                return p.pressure;
        ADD_FAILURE() << "no exit probe";
        return r.output.probes.front().pressure;
    };
    const std::vector<double>& p0 = exitTrace(f);
    const std::vector<double>& p1 = exitTrace(*reference);
    // The lag that best aligns the two recordings.
    double best = -1e300;
    long lag = 0;
    const long reach = static_cast<long>(std::lround(60e-6 / f.output.dt));
    for (long shift = -reach; shift <= reach; ++shift) {
        double sum = 0.0;
        for (size_t n = 0; n < p0.size(); ++n) {
            const long m = static_cast<long>(n) + shift;
            if (m >= 0 && m < static_cast<long>(p1.size()))
                sum += p0[n] * p1[static_cast<size_t>(m)];
        }
        if (sum > best) {
            best = sum;
            lag = shift;
        }
    }
    const double expected = (std::sqrt(1.4) - 1.0) * 2.0 * e.structureRadius / medium.soundSpeed;  // 26.7 microseconds
    EXPECT_NEAR(lag * f.output.dt, expected, 0.25 * expected);
}
