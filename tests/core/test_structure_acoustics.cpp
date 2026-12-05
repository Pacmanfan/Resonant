// Acoustic models of engineered wave structures (RES-META-018): plane waves through layered fluids against
// closed forms (interface, matching layer, half-wave window, critical angle, attenuation, the periodic
// dispersion relation); a structure written into the full-wave grid; a heterogeneous medium from property
// fields; and the full-wave solver against the layered model on the same structure (two formulations).
#include "acoustics/LayeredAcoustics.h"
#include "fdtd/FdtdRun.h"
#include "fdtd/StructureGrid.h"
#include "metastructure/Fidelity.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;
const AcousticHalfSpace kAir{1.2, 343.0};
const AcousticHalfSpace kWater{998.0, 1482.0};

StructureMaterial fluid(const std::string& id, double density, double speed, double attenuation = 0.0)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    m.attenuation = attenuation;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("heavy", 4.8, 200.0), fluid("water", 998.0, 1482.0), fluid("foam", 30.0, 300.0, 4.0)})
        m.byId.emplace(s.id, s);
    return m;
}

// Pressure at a probe of a duct (two cells wide, rigid sides, absorbing ends) for a pulse from a column of sources.
std::vector<double> ductProbe(fdtd::GridSpec grid, int source, int probe, double seconds, double pulseHz)
{
    fdtd::Problem problem;
    problem.grid = std::move(grid);
    fdtd::Waveform w;
    w.kind = fdtd::WaveformKind::Ricker;
    w.frequencyHz = pulseHz;
    for (int j = 0; j < problem.grid.ny; ++j)
        problem.sources.push_back({source, j, 0, 1.0, 0.0, w});
    problem.probes = {{Id("p"), "p", Vec3::Zero(), probe, 0, 0}};
    problem.steps = std::lround(seconds / problem.grid.dt);
    fdtd::RunOutput out;
    const fdtd::RunEnd end = fdtd::run(problem, out);
    EXPECT_EQ(end.kind, fdtd::RunEnd::Kind::Completed) << end.message;
    return out.probes.empty() ? std::vector<double>{} : out.probes[0].pressure;
}

Complex component(const std::vector<double>& signal, double dt, double f)
{
    Complex sum = 0.0;
    for (size_t n = 0; n < signal.size(); ++n)
        sum += signal[n] * std::polar(1.0, -2.0 * kPi * f * static_cast<double>(n) * dt);
    return sum;
}

fdtd::GridSpec duct(int nx, double dx)
{
    fdtd::GridSpec g;
    g.nx = nx;
    g.ny = 2;
    g.nz = 1;
    g.dx = dx;
    g.materials = {fdtd::CellMaterial{"air", 1.2, 343.0, 0.0, false, false}};
    g.boundary.fill(fdtd::BoundaryKind::Rigid);
    g.boundary[fdtd::XMin] = fdtd::BoundaryKind::Absorbing;
    g.boundary[fdtd::XMax] = fdtd::BoundaryKind::Absorbing;
    g.pmlCells = 16;
    g.dt = 0.7 * dx / 343.0;
    g.compute.threads = 1;  // two rows: threads would only wait for each other
    return g;
}

}  // namespace

TEST(LayeredAcoustics, InterfaceMatchingLayerAndHalfWaveWindowFollowTheClosedForms)
{
    // No layers: the interface between two fluids. R = (Z2 - Z1) / (Z2 + Z1), T = 2 Z2 / (Z2 + Z1).
    const double z1 = kAir.impedance(), z2 = kWater.impedance();
    LayeredResponse r = layeredResponse({}, kAir, kWater, 1000.0);
    EXPECT_NEAR(r.reflection.real(), (z2 - z1) / (z2 + z1), 1e-12);
    EXPECT_NEAR(r.reflection.imag(), 0.0, 1e-12);
    EXPECT_NEAR(r.transmission.real(), 2.0 * z2 / (z2 + z1), 1e-12);
    EXPECT_NEAR(r.reflectedPower + r.transmittedPower, 1.0, 1e-12);
    EXPECT_NEAR(r.transmittedPower, 4.0 * z1 * z2 / ((z1 + z2) * (z1 + z2)), 1e-12);
    EXPECT_NEAR(r.absorbedPower, 0.0, 1e-12);

    // A quarter-wave layer of impedance sqrt(Z1 Z2) removes the reflection at its frequency.
    const double f = 20000.0, cm = 1000.0, zm = std::sqrt(z1 * z2);
    const AcousticLayer matching{cm / f / 4.0, zm / cm, cm, 0.0};
    r = layeredResponse({matching}, kAir, kWater, f);
    EXPECT_LT(std::abs(r.reflection), 1e-12);
    EXPECT_NEAR(r.transmittedPower, 1.0, 1e-12);
    // Away from it the reflection returns.
    EXPECT_GT(layeredResponse({matching}, kAir, kWater, 2.0 * f).reflectedPower, 0.99);

    // A half-wave layer of any impedance between equal media is transparent; a quarter-wave one reflects
    // ((Z^2 - Z0^2) / (Z^2 + Z0^2))^2.
    const AcousticLayer plate{0.01, 1180.0, 2730.0, 0.0};
    const double fHalf = 2730.0 / (2.0 * 0.01), zp = 1180.0 * 2730.0, z0 = kWater.impedance();
    r = layeredResponse({plate}, kWater, kWater, fHalf);
    EXPECT_NEAR(r.transmittedPower, 1.0, 1e-10);
    EXPECT_NEAR(std::abs(r.transmission), 1.0, 1e-10);
    r = layeredResponse({plate}, kWater, kWater, 0.5 * fHalf);
    const double q = (zp * zp - z0 * z0) / (zp * zp + z0 * z0);
    EXPECT_NEAR(r.reflectedPower, q * q, 1e-12);
    EXPECT_NEAR(r.reflectedPower + r.transmittedPower, 1.0, 1e-12);

    // The mass law for a thin heavy wall in air: T ~ (2 Z0 / (w m))^2 for w m >> Z0.
    const AcousticLayer wall{0.001, 7850.0, 5900.0, 0.0};
    r = layeredResponse({wall}, kAir, kAir, 1000.0);
    const double wm = 2.0 * kPi * 1000.0 * 7.85;
    EXPECT_NEAR(r.transmittedPower, 1.0 / (1.0 + (wm / (2.0 * kAir.impedance())) * (wm / (2.0 * kAir.impedance()))), 2e-4 * r.transmittedPower);
}

TEST(LayeredAcoustics, ObliqueIncidenceCriticalAngleAndAttenuation)
{
    // Oblique incidence on an interface: R = (Z2/cos t2 - Z1/cos t1) / (Z2/cos t2 + Z1/cos t1), Snell for t2.
    const AcousticHalfSpace slow{1000.0, 1000.0}, fast{1200.0, 1500.0};
    const double t1 = 0.4, t2 = std::asin(1.5 * std::sin(t1));
    const double za = 1000.0 * 1000.0 / std::cos(t1), zb = 1200.0 * 1500.0 / std::cos(t2);
    LayeredResponse r = layeredResponse({}, slow, fast, 5000.0, t1);
    EXPECT_NEAR(r.reflection.real(), (zb - za) / (zb + za), 1e-12);
    EXPECT_NEAR(r.reflectedPower + r.transmittedPower, 1.0, 1e-12);
    // The intromission angle of this pair: no reflection where Z2/cos t2 = Z1/cos t1.
    // sin^2 t = ((rho2 c2)^2 - (rho1 c1)^2) / ((rho2 c2)^2 - (rho1 c2)^2) has no solution here (it exceeds one);
    // beyond the critical angle asin(c1 / c2) all power is reflected.
    const double critical = std::asin(1000.0 / 1500.0);
    r = layeredResponse({}, slow, fast, 5000.0, critical + 0.05);
    EXPECT_NEAR(r.reflectedPower, 1.0, 1e-12);
    EXPECT_NEAR(r.transmittedPower, 0.0, 1e-12);
    EXPECT_TRUE(r.evanescentOutput);
    r = layeredResponse({}, slow, fast, 5000.0, critical - 0.05);
    EXPECT_FALSE(r.evanescentOutput);
    EXPECT_GT(r.transmittedPower, 0.1);
    // A lighter, slower second fluid has an angle of full transmission:
    // sin^2 t = (1 - (Z1/Z2)^2) / (1 - (rho1/rho2)^2) for the angle in the first fluid.
    const AcousticHalfSpace a{1000.0, 1500.0}, b{1500.0, 1200.0};
    const double ratioZ = a.impedance() / b.impedance(), ratioRho = 1000.0 / 1500.0;
    const double intromission = std::asin(std::sqrt((1.0 - ratioZ * ratioZ) / (1.0 - ratioRho * ratioRho)));
    EXPECT_LT(layeredResponse({}, a, b, 5000.0, intromission).reflectedPower, 1e-20);

    // An attenuating layer matched to its surroundings: no reflection, |T| = exp(-alpha d), and the
    // missing power is reported as absorbed.
    // (The layer's impedance rho w / k is complex by alpha / k = 0.14 %, hence the small reflection.)
    const AcousticLayer lossy{0.05, 1.2, 343.0, 0.5};
    r = layeredResponse({lossy}, kAir, kAir, 20000.0);
    EXPECT_NEAR(std::abs(r.transmission), std::exp(-0.5 * 0.05), 2e-4);
    EXPECT_LT(r.reflectedPower, 1e-6);
    EXPECT_NEAR(r.absorbedPower, 1.0 - std::exp(-2.0 * 0.5 * 0.05), 5e-4);
    EXPECT_NEAR(r.reflectedPower + r.transmittedPower + r.absorbedPower, 1.0, 1e-12);
}

TEST(LayeredAcoustics, PeriodicLayersFollowTheDispersionRelationAndFiniteStacksDecayInTheStopBand)
{
    // cos(q a) = cos(kA dA) cos(kB dB) - (ZA/ZB + ZB/ZA) sin(kA dA) sin(kB dB) / 2.
    const std::vector<AcousticLayer> cell{{0.03, 1.2, 343.0, 0.0}, {0.01, 4.8, 200.0, 0.0}};
    const double za = 1.2 * 343.0, zb = 4.8 * 200.0, a = 0.04;
    for (double f : {500.0, 2000.0, 3500.0, 5000.0, 7000.0}) {
        const double ka = 2.0 * kPi * f / 343.0 * 0.03, kb = 2.0 * kPi * f / 200.0 * 0.01;
        const double rhs = std::cos(ka) * std::cos(kb) - 0.5 * (za / zb + zb / za) * std::sin(ka) * std::sin(kb);
        EXPECT_NEAR(layeredBlochRhs(cell, f).real(), rhs, 1e-12) << f;
        EXPECT_NEAR(layeredBlochRhs(cell, f).imag(), 0.0, 1e-12) << f;
        const Complex q = layeredBlochWavenumber(cell, f);
        EXPECT_LE(q.imag(), 1e-12);
        if (std::abs(rhs) <= 1.0) {
            EXPECT_NEAR(std::cos(q.real() * a), rhs, 1e-10) << f;
            EXPECT_NEAR(q.imag(), 0.0, 1e-9) << f;
        } else {
            EXPECT_NEAR(std::cosh(q.imag() * a), std::abs(rhs), 1e-9 * std::abs(rhs)) << f;
        }
    }
    const auto stops = layeredStopBands(cell, 9000.0);
    ASSERT_GE(stops.size(), 2u);
    // The edges are the roots of |rhs| = 1.
    for (const auto& band : stops)
        for (double edge : {band.first, band.second})
            EXPECT_NEAR(std::abs(layeredBlochRhs(cell, edge).real()), 1.0, 1e-9);
    EXPECT_NEAR(stops[0].first, 2736.5, 0.5);
    EXPECT_NEAR(stops[0].second, 4455.7, 0.5);
    // Long waves: c_eff = sqrt(K_eff / rho_eff) with the thickness-weighted density and compressibility.
    const double rho = (0.03 * 1.2 + 0.01 * 4.8) / a, comp = (0.03 / (1.2 * 343.0 * 343.0) + 0.01 / (4.8 * 200.0 * 200.0)) / a;
    EXPECT_NEAR(2.0 * kPi * 20.0 / layeredBlochWavenumber(cell, 20.0).real(), std::sqrt(1.0 / (rho * comp)), 0.02);

    // A finite stack inside the stop band: the transmitted amplitude falls by exp(Im(q) a) per added cell.
    const double f = 3500.0;
    const auto stack = [&](int n) {
        std::vector<AcousticLayer> layers;
        for (int i = 0; i < n; ++i)
            layers.insert(layers.end(), cell.begin(), cell.end());
        return layeredResponse(layers, kAir, kAir, f);
    };
    const double perCell = std::exp(layeredBlochWavenumber(cell, f).imag() * a);
    EXPECT_NEAR(std::abs(stack(9).transmission) / std::abs(stack(8).transmission), perCell, 1e-3 * perCell);
    EXPECT_LT(stack(8).transmittedPower, 1e-4);
    EXPECT_NEAR(stack(8).reflectedPower + stack(8).transmittedPower, 1.0, 1e-12);  // reflected, not absorbed
    EXPECT_NEAR(stack(8).absorbedPower, 0.0, 1e-12);
    // In a pass band the same stack transmits.
    EXPECT_GT(layeredResponse(std::vector<AcousticLayer>(cell.begin(), cell.end()), kAir, kAir, 1000.0).transmittedPower, 0.9);
}

TEST(LayeredAcoustics, TheBandSearchFindsBandsThatMeetWhereAGapClosesAndGapsNarrowerThanItsScan)
{
    // REQ-CHAT-20261204-006. A band edge used to be a sign change of rhs -/+ 1 between two frequencies of the scan, so
    // a gap that closes (rhs touches 1 and turns back) was not seen, nor were its two bands.
    // (1) An exact quarter-wave stack: air and a heavy gas, both with a transit time of 1e-4 s, a quarter wavelength at
    // f0 = 2500 Hz. With p = pi f / (2 f0) in both layers cos(q a) = 1 - sin^2(p) (1 + r)^2 / (2 r), r = Z1 / Z2, so the
    // bands are p = m pi -+ asin(sqrt(2 r (1 - cos(q a))) / (1 + r)); at the zone centre (cos(q a) = 1) every gap
    // closes, at f = 2 m f0, a double root; at the zone edge the gaps lie between p = (m + 1/2) pi -+ theta,
    // theta = asin(|1 - r| / (1 + r)).
    const double f0 = 2500.0, r = (1.2 * 343.0) / (4.8 * 200.0), fmax = 7.5 * f0;
    const std::vector<AcousticLayer> quarter{{0.0343, 1.2, 343.0, 0.0}, {0.02, 4.8, 200.0, 0.0}};
    const auto closedForm = [&](double cosQa) {
        const double beta = std::asin(std::sqrt(2.0 * r * (1.0 - cosQa)) / (1.0 + r));
        std::vector<double> f{2.0 * f0 * beta / kPi};
        for (int m = 1; m < 10; ++m)
            for (const double p : {m * kPi - beta, m * kPi + beta})
                if (2.0 * f0 * p / kPi <= fmax)
                    f.push_back(2.0 * f0 * p / kPi);
        std::sort(f.begin(), f.end());
        return f;
    };
    const LayeredDispersion relation(quarter, fmax);
    for (const double cosQa : {1.0, 0.9, 0.3, -0.4, -0.95, -1.0}) {
        const std::vector<double> expected = closedForm(cosQa), found = relation.frequencies(cosQa);
        ASSERT_EQ(found.size(), expected.size()) << cosQa;
        for (size_t n = 0; n < found.size(); ++n)
            EXPECT_NEAR(found[n], expected[n], 1e-10 * expected[n] + 1e-9) << cosQa << " " << n;
    }
    // At the zone centre: f = 0, then the pairs that meet at 2 f0, 4 f0 and 6 f0, the same frequency twice.
    const std::vector<double> centre = relation.frequencies(1.0);
    ASSERT_EQ(centre.size(), 7u);
    EXPECT_EQ(centre[0], 0.0);
    for (size_t m = 1; m <= 3; ++m) {
        EXPECT_EQ(centre[2 * m - 1], centre[2 * m]) << m;
        EXPECT_NEAR(centre[2 * m], 2.0 * m * f0, 1e-12 * f0) << m;
    }
    EXPECT_EQ(relation.frequencies(1.0, 3).size(), 3u);  // a count stops the search
    // The touching extrema are reported as such; the gaps are the four at the zone edge, none where the gaps close.
    int touching = 0;
    for (const auto& e : relation.extrema())
        touching += e.touching ? 1 : 0;
    EXPECT_EQ(touching, 3);
    const double theta = std::asin(std::abs(1.0 - r) / (1.0 + r));
    for (const auto& stops : {relation.stopBands(), layeredStopBands(quarter, fmax)}) {
        ASSERT_EQ(stops.size(), 4u);
        for (size_t m = 0; m < 4; ++m) {
            EXPECT_NEAR(stops[m].first, f0 * (2.0 * m + 1.0 - 2.0 * theta / kPi), 1e-10 * f0) << m;
            EXPECT_NEAR(stops[m].second, f0 * (2.0 * m + 1.0 + 2.0 * theta / kPi), 1e-10 * f0) << m;
        }
    }

    // (2) A gap that closes at the zone edge: the heavy layer twice as long in time (2e-4 s). At f = m 5000 Hz both
    // layers are whole half-wavelengths, sin = 0 in both, and cos(q a) = cos(m pi) cos(2 m pi) = (-1)^m: rhs touches
    // -1 at 5000 Hz and +1 at 10000 Hz and turns back.
    const std::vector<AcousticLayer> halfAndWhole{{0.0343, 1.2, 343.0, 0.0}, {0.04, 4.8, 200.0, 0.0}};
    const LayeredDispersion second(halfAndWhole, 12000.0);
    for (const auto& [cosQa, f] : {std::pair{-1.0, 5000.0}, std::pair{1.0, 10000.0}}) {
        const std::vector<double> roots = second.frequencies(cosQa);
        EXPECT_EQ(std::count_if(roots.begin(), roots.end(), [&](double x) { return std::abs(x - f) < 1e-9 * f; }), 2) << f;
        for (const auto& band : second.stopBands())
            EXPECT_FALSE(band.first < f + 1.0 && band.second > f - 1.0) << f << ": a closed gap is not a stop band";
    }

    // (3) A gap narrower than the scan step: the heavy layer 0.1 % longer opens the zone-centre gap near 2 f0 by about
    // 2 Hz, while the scan steps by 7.5 Hz and no frequency of the scan falls inside it. Its edges are the roots of
    // Rytov's relation, written here and refined by bisection around its maximum.
    const std::vector<AcousticLayer> detuned{{0.0343, 1.2, 343.0, 0.0}, {0.02 * 1.001, 4.8, 200.0, 0.0}};
    const auto rytov = [&](double f) {
        const double p1 = 2.0 * kPi * f * 0.0343 / 343.0, p2 = 2.0 * kPi * f * 0.02 * 1.001 / 200.0;
        return std::cos(p1) * std::cos(p2) - 0.5 * (r + 1.0 / r) * std::sin(p1) * std::sin(p2);
    };
    double peak = 4990.0;
    for (double f = 4990.0; f <= 5000.0; f += 1e-4)
        if (rytov(f) > rytov(peak))
            peak = f;
    ASSERT_GT(rytov(peak), 1.0 + 1e-7);
    const auto edge = [&](double lo, double hi) {
        const bool below = rytov(lo) < 1.0;
        for (int it = 0; it < 100; ++it)
            ((rytov(0.5 * (lo + hi)) < 1.0) == below ? lo : hi) = 0.5 * (lo + hi);
        return 0.5 * (lo + hi);
    };
    const double lower = edge(peak - 20.0, peak), upper = edge(peak, peak + 20.0);
    ASSERT_LT(upper - lower, 2.5);
    const int samples = 2500;
    const double step = fmax / samples;
    ASSERT_GT(std::ceil(lower / step) * step, upper) << "a frequency of the scan lies in the gap";
    const LayeredDispersion narrow(detuned, fmax, samples);
    const auto stops = narrow.stopBands();
    const auto inGap = std::find_if(stops.begin(), stops.end(), [&](const auto& b) { return b.first < peak && b.second > peak; });
    ASSERT_NE(inGap, stops.end());
    EXPECT_NEAR(inGap->first, lower, 1e-9 * lower);
    EXPECT_NEAR(inGap->second, upper, 1e-9 * upper);
    // Its two band edges at the zone centre, one on each side.
    const std::vector<double> roots = narrow.frequencies(1.0);
    EXPECT_EQ(std::count_if(roots.begin(), roots.end(), [&](double x) { return std::abs(x - lower) < 1e-9 * lower || std::abs(x - upper) < 1e-9 * upper; }), 2);
}

TEST(StructureGrid, AStructureIsWrittenIntoTheGridWithItsMaterialsAndStatedLimits)
{
    // 4 x 3 cells of 20 mm with steel-like rigid rods of 6 mm radius, on a 1 mm grid.
    Assembly s;
    s.cell = circularInclusionCell(Lattice::square(0.02), 0.006, "air", "heavy");
    s.counts = {4, 3, 1};
    s.origin = Vec3(0.03, 0.01, 0.0);
    s.defects.push_back({{1, 1, 0}, DefectKind::Missing, {}, std::nullopt, ""});
    const auto resolved = s.resolve();
    ASSERT_TRUE(resolved);
    fdtd::GridSpec g;
    g.nx = 140;
    g.ny = 80;
    g.dx = 1e-3;
    g.materials = {fdtd::CellMaterial{"air", 1.2, 343.0, 0.0, false, false}};
    g.dt = 0.9 * fdtd::stabilityLimit(g.dx, 343.0, 2);
    const auto report = fdtd::rasterizeStructure(resolved.value(), materials(), Vec3::Zero(), g);
    ASSERT_TRUE(report) << report.message();
    EXPECT_EQ(report.value().structureCells, 80u * 60u);
    // Eleven rods of area pi r^2 = 113.1 cells each, stepped at the cell size.
    EXPECT_NEAR(static_cast<double>(report.value().cellsByMaterial.at("heavy")), 11.0 * kPi * 36.0, 0.03 * 11.0 * kPi * 36.0);
    EXPECT_EQ(report.value().cellsByMaterial.at("air") + report.value().cellsByMaterial.at("heavy"), 4800u);
    EXPECT_NEAR(report.value().smallestFeatureCells, 12.0, 1e-9);
    EXPECT_TRUE(report.value().warnings.empty());
    ASSERT_EQ(g.materials.size(), 3u);  // background, the structure's air, the rods
    // A rod's centre, the missing cell's centre, and outside the structure.
    const auto materialAt = [&](double x, double y) { return g.materials[g.cellMaterial[g.interiorIndex(static_cast<int>(x / g.dx), static_cast<int>(y / g.dx), 0)]]; };
    EXPECT_EQ(materialAt(0.04, 0.02).density, 4.8);
    EXPECT_EQ(materialAt(0.06, 0.04).density, 1.2);
    EXPECT_EQ(materialAt(0.08, 0.04).density, 4.8);
    EXPECT_EQ(g.cellMaterial[g.interiorIndex(5, 5, 0)], 0);
    EXPECT_TRUE(g.validate().ok()) << g.validate().message();

    // Rigid and pressure-release treatments become the solver's own cell kinds; resonators and interface
    // conditions are listed as not represented; a feature of two cells is warned about.
    Assembly t = s;
    t.cell.regions[0].treatment = "rigid";
    t.cell.regions[0].shape.radius = 0.001;
    t.cell.resonators.push_back({"r", "mass-spring", Vec3(0.01, 0.01, 0), {{"mass", 1e-3}, {"stiffness", 100.0}}});
    t.cell.interfaces.push_back({"i", "inclusion", "", "impedance", {{"impedance", 1e5}}, ""});
    fdtd::GridSpec g2 = g;
    g2.materials.resize(1);
    g2.cellMaterial.clear();
    const auto r2 = fdtd::rasterizeStructure(t.resolve().value(), materials(), Vec3::Zero(), g2);
    ASSERT_TRUE(r2) << r2.message();
    EXPECT_GT(r2.value().rigidCells, 0u);
    EXPECT_TRUE(g2.materials.back().rigid || g2.materials[1].rigid);
    EXPECT_EQ(r2.value().warnings.size(), 1u);
    EXPECT_NEAR(r2.value().smallestFeatureCells, 2.0, 1e-9);
    EXPECT_EQ(r2.value().notRepresented.size(), 3u);
    // An unresolved material is refused.
    Assembly u = s;
    u.cell.regions[0].materialId = "mystery";
    fdtd::GridSpec g3 = g;
    g3.materials.resize(1);
    g3.cellMaterial.clear();
    EXPECT_FALSE(fdtd::rasterizeStructure(u.resolve().value(), materials(), Vec3::Zero(), g3));
}

TEST(StructureGrid, HeterogeneousMediaFromPropertyFieldsExactOrInStatedLevels)
{
    fdtd::GridSpec g;
    g.nx = 200;
    g.ny = 4;
    g.dx = 1e-3;
    g.materials = {fdtd::CellMaterial{"air", 1.2, 343.0, 0.0, false, false}};
    g.dt = 0.5 * g.dx / 600.0;
    // Three layers: exactly three materials.
    const auto layers = [](const Vec3& p) {
        return p.x() < 0.05 ? fdtd::MediumSample{1.2, 343.0, 0.0} : p.x() < 0.1 ? fdtd::MediumSample{4.8, 200.0, 0.5} : fdtd::MediumSample{2.0, 500.0, 0.0};
    };
    fdtd::GridSpec exact = g;
    auto r = fdtd::applyMediumField(exact, Vec3::Zero(), layers, {0, 0, 0}, {200, 4, 1}, 100);
    ASSERT_TRUE(r) << r.message();
    EXPECT_TRUE(r.value().exact);
    EXPECT_EQ(r.value().levels, 3u);
    EXPECT_EQ(r.value().maxDensityError, 0.0);
    EXPECT_EQ(r.value().maxSoundSpeedError, 0.0);
    EXPECT_EQ(exact.materials[exact.cellMaterial[exact.interiorIndex(70, 2, 0)]].attenuation, 0.5);

    // A continuous gradient of the sound speed (a graded index) in 40 levels: each cell within the level's width.
    const auto graded = [](const Vec3& p) { return fdtd::MediumSample{1.2 + 20.0 * p.x(), 343.0 * (1.0 + 2.0 * p.x()), 0.0}; };
    fdtd::GridSpec levels = g;
    r = fdtd::applyMediumField(levels, Vec3::Zero(), graded, {0, 0, 0}, {200, 4, 1}, 40);
    ASSERT_TRUE(r) << r.message();
    EXPECT_FALSE(r.value().exact);
    EXPECT_EQ(r.value().levels, 40u);
    EXPECT_LT(r.value().maxSoundSpeedError, 0.006);  // 200 distinct speeds in 40 levels: half a level of 5 cells
    EXPECT_GT(r.value().maxSoundSpeedError, 0.001);
    EXPECT_LT(r.value().maxDensityError, 0.04);       // the density changes by 1.7 % per cell at the light end
    // With enough levels the same field is exact.
    fdtd::GridSpec all = g;
    r = fdtd::applyMediumField(all, Vec3::Zero(), graded, {0, 0, 0}, {200, 4, 1}, 200);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.value().exact);
    EXPECT_EQ(r.value().levels, 200u);
    // Refusals.
    fdtd::GridSpec bad = g;
    EXPECT_FALSE(fdtd::applyMediumField(bad, Vec3::Zero(), graded, {0, 0, 0}, {201, 4, 1}, 40));
    EXPECT_FALSE(fdtd::applyMediumField(bad, Vec3::Zero(), graded, {0, 0, 0}, {200, 4, 1}, 300));
    EXPECT_FALSE(fdtd::applyMediumField(bad, Vec3::Zero(), [](const Vec3&) { return fdtd::MediumSample{-1.0, 343.0, 0.0}; }, {0, 0, 0}, {200, 4, 1}, 40));
}

TEST(StructureGrid, TheFullWaveSolverAgreesWithTheLayeredModelOnAPeriodicStack)
{
    // Six cells of 30 mm air and 10 mm of a heavy, slow gas in a duct: the transmission from two full-wave
    // runs (with and without the stack) against the transfer matrices. Two formulations of the same physics:
    // one steps the heterogeneous equations in time on a grid, the other multiplies closed-form matrices.
    Assembly s;
    s.cell = layeredCell(0.03, 0.01, "air", "heavy");
    s.counts = {6, 1, 1};
    s.origin = Vec3(0.6, 0.0, 0.0);
    const auto resolved = s.resolve();
    ASSERT_TRUE(resolved);
    const double dx = 1e-3;
    fdtd::GridSpec reference = duct(1400, dx);
    fdtd::GridSpec loaded = reference;
    const auto report = fdtd::rasterizeStructure(resolved.value(), materials(), Vec3::Zero(), loaded);
    ASSERT_TRUE(report) << report.message();
    EXPECT_EQ(report.value().cellsByMaterial.at("heavy"), 6u * 10u * 2u);
    const double seconds = 30e-3;
    const std::vector<double> without = ductProbe(reference, 200, 1000, seconds, 4000.0);
    const std::vector<double> with = ductProbe(loaded, 200, 1000, seconds, 4000.0);
    ASSERT_EQ(without.size(), with.size());
    std::vector<AcousticLayer> layers;
    for (int n = 0; n < 6; ++n) {
        layers.push_back({0.03, 1.2, 343.0, 0.0});
        layers.push_back({0.01, 4.8, 200.0, 0.0});
    }
    for (double f : {1000.0, 2000.0, 2500.0, 5000.0, 6000.0}) {  // pass bands
        const double measured = std::norm(component(with, loaded.dt, f) / component(without, reference.dt, f));
        EXPECT_NEAR(measured, layeredResponse(layers, kAir, kAir, f).transmittedPower, 0.02) << f;
    }
    for (double f : {3000.0, 3500.0, 4000.0}) {  // the first stop band, 2737 to 4456 Hz
        const double measured = std::norm(component(with, loaded.dt, f) / component(without, reference.dt, f));
        const double expected = layeredResponse(layers, kAir, kAir, f).transmittedPower;
        EXPECT_LT(expected, 0.004);
        EXPECT_NEAR(measured, expected, 0.25 * expected + 2e-4) << f;
    }
}

TEST(Fidelity, SixClassesWithTheirAssumptions)
{
    EXPECT_EQ(allFidelities().size(), 6u);
    for (Fidelity f : allFidelities()) {
        Fidelity back = Fidelity::Modal;
        EXPECT_TRUE(fidelityFromString(toString(f), back));
        EXPECT_EQ(back, f);
        EXPECT_GE(assumptionsOf(f).size(), 2u) << toString(f);
    }
    Fidelity f = Fidelity::Modal;
    EXPECT_FALSE(fidelityFromString("exact", f));
    EXPECT_EQ(toString(Fidelity::TransientSpatial), "transient spatial model");
}
