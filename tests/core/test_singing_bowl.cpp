// The singing bowl's wall (REQ-CHAT-20261130-011, Prompt 40 stage 3a, RES-VMF-020..024): the closed
// revolved bottom against the clamped circular plate's Bessel roots, the thin-ring and the shell
// limits against their closed forms, the bowl's modes classified by nodal diameters and circles, the
// free and the cushioned base, and the steady response to a force at the rim.

#include "coupling/SingingBowl.h"
#include "mechanics/LayeredSolid.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;

mechanics::ElasticMaterial bronze()
{
    mechanics::ElasticMaterial m;
    m.name = "bronze";
    m.youngsModulus = 100e9;
    m.poissonsRatio = 0.34;
    m.density = 8600.0;
    return m;
}

// The clamped circular plate's frequency parameter lambda for n nodal diameters: the k-th root of
// J_n(l) I_n'(l) - I_n(l) J_n'(l) = 0 (Leissa, Vibration of Plates, eq. 2.4), found by bisection on the
// standard library's Bessel functions - independent of the solver.
double clampedRoot(int n, int k)
{
    const auto f = [n](double l) {
        const double jn = std::cyl_bessel_j(n, l), in = std::cyl_bessel_i(n, l);
        const double jd = n == 0 ? -std::cyl_bessel_j(1, l) : 0.5 * (std::cyl_bessel_j(n - 1, l) - std::cyl_bessel_j(n + 1, l));
        const double id = n == 0 ? std::cyl_bessel_i(1, l) : 0.5 * (std::cyl_bessel_i(n - 1, l) + std::cyl_bessel_i(n + 1, l));
        return jn * id - in * jd;
    };
    int found = 0;
    double a = 0.5, fa = f(a);
    for (double b = a + 0.01; b < 40.0; b += 0.01) {
        const double fb = f(b);
        if ((fa > 0) != (fb > 0)) {
            double lo = b - 0.01, hi = b;
            for (int i = 0; i < 80; ++i) {
                const double mid = 0.5 * (lo + hi);
                ((f(lo) > 0) != (f(mid) > 0) ? hi : lo) = mid;
            }
            if (++found == k)
                return 0.5 * (lo + hi);
        }
        fa = fb;
    }
    return 0.0;
}

// A free wall's modes, classified by its edge at u = 1.
struct Wall {
    mechanics::LayeredBody body;
    mechanics::LayeredMesh mesh;
    std::vector<RevolvedMode> modes;
};

Wall freeWall(const RevolvedWall& w, int count, const mechanics::LayeredSupports& supports = {})
{
    Wall out;
    auto body = revolvedWallBody(w);
    EXPECT_TRUE(body) << body.message();
    out.body = body.value();
    auto mesh = mechanics::meshLayeredBody(out.body, supports);
    EXPECT_TRUE(mesh) << mesh.message();
    out.mesh = mesh.take();
    const auto system = mechanics::assemble(out.mesh.structure);
    auto modes = mechanics::solveModal(out.mesh.structure, system, count);
    EXPECT_TRUE(modes) << modes.message();
    std::vector<double> f;
    std::vector<Eigen::VectorXd> shapes;
    for (const auto& m : modes.value().modes) {
        f.push_back(m.frequencyHz);
        shapes.push_back(m.shape);
    }
    out.modes = classifyRevolvedModes(out.body, out.mesh, system, f, shapes, 1.0);
    return out;
}

const RevolvedMode* lowest(const std::vector<RevolvedMode>& modes, const std::string& kind, int n)
{
    for (const auto& m : modes)
        if (m.kind == kind && m.nodalDiameters == n)
            return &m;
    return nullptr;
}

// The in-plane bending of a thin ring of mean radius R: omega^2 = B n^2 (n^2 - 1)^2 / (m R^4 (n^2 + 1)),
// B the bending stiffness and m the mass per unit length.
double ringFrequency(int n, double bending, double massPerLength, double radius)
{
    const double nn = n * n;
    return std::sqrt(bending * nn * (nn - 1) * (nn - 1) / (massPerLength * std::pow(radius, 4) * (nn + 1))) / (2 * kPi);
}

// The reference bowl's modes on its default mesh, solved once for the tests that read them.
const SingingBowlModes& referenceModes()
{
    static const SingingBowlModes modes = [] {
        auto m = singingBowlModes(SingingBowl::reference(), 24);
        EXPECT_TRUE(m) << m.message();
        return m ? m.take() : SingingBowlModes{};
    }();
    return modes;
}

// A coarser bowl for the tests of behaviour (the support, the response), not of accuracy: its
// elements are about four wall thicknesses long, its (2, 0) mode about 1 % high.
SingingBowl coarseBowl()
{
    SingingBowl b = SingingBowl::reference();
    b.elementsAlong = 12;
    b.elementsAround = 32;
    return b;
}

}  // namespace

TEST(SingingBowl, TheClosedRevolvedBottomIsTheClampedCircularPlate)
{
    // A flat disk revolved from its centre: the elements around the axis collapse into wedges and
    // their nodes merge - the bowl's closed bottom. Clamped at its rim, its modes are the clamped
    // circular plate's: omega = lambda^2 / a^2 sqrt(D / (rho h)).
    const double a = 0.1, h = 0.002;
    const auto mat = bronze();
    RevolvedWall w;
    w.meridian = {{0.0, 0.0}, {0.5 * a, 0.0}, {a, 0.0}};
    w.startThickness = w.endThickness = h;
    w.material = mat;
    w.elementsAlong = 40;  // converged along the radius: 10 give +1.1 %, 20 give +0.4 % (the fundamental)
    w.elementsAround = 24;  // a flat plate does not lock with long elements around; 24 resolve n = 2
    w.elementsThrough = 2;
    mechanics::LayeredSupports clamped;
    clamped.clamped = {mechanics::BodyEdge::U1};
    auto body = revolvedWallBody(w);
    ASSERT_TRUE(body) << body.message();
    auto solved = mechanics::solveLayeredModal(body.value(), clamped, 8);
    ASSERT_TRUE(solved) << solved.message();
    const double d = mat.youngsModulus * h * h * h / (12 * (1 - mat.poissonsRatio * mat.poissonsRatio));
    const double scale = std::sqrt(d / (mat.density * h)) / (a * a) / (2 * kPi);
    // (n, k): (0, 1), (1, 1) twice, (2, 1) twice, (0, 2).
    const std::vector<std::pair<int, int>> order = {{0, 1}, {1, 1}, {1, 1}, {2, 1}, {2, 1}, {0, 2}};
    for (size_t i = 0; i < order.size(); ++i) {
        const double lambda = clampedRoot(order[i].first, order[i].second);
        const double expected = lambda * lambda * scale;
        const double got = solved.value().frequencies[i];
        std::printf("clamped disk mode %zu (n %d): %.2f Hz against %.2f Hz (lambda^2 %.4f): %+.3f %%\n", i, order[i].first, got, expected,
                    lambda * lambda, 100 * (got / expected - 1));
        EXPECT_NEAR(got / expected, 1.0, 0.003) << i;
    }
}

TEST(SingingBowl, AShortRingIsTheThinRingAndALongCylinderTheShell)
{
    // The two limits of a wall of revolution. A ring of square section bends in its plane with E I:
    // its hoop stress is uniaxial. A long open cylinder's lowest mode of each n deforms every section
    // alike, in plane strain: its bending stiffness is the plate's D = E t^3 / (12 (1 - nu^2)) (Love's
    // inextensional modes). The two differ by 1 / sqrt(1 - nu^2) = 6.4 % for bronze, and the solid
    // must land on the right one each time.
    const auto mat = bronze();
    const double r = 0.1;
    {
        const double t = 0.004, h = 0.004, rm = r + 0.5 * t;
        RevolvedWall w;
        w.meridian = {{r, 0.0}, {r, 0.5 * h}, {r, h}};
        w.startThickness = w.endThickness = t;
        w.material = mat;
        w.elementsAlong = 2;
        w.elementsAround = 64;
        w.elementsThrough = 2;
        const Wall ring = freeWall(w, 20);
        for (int n = 2; n <= 4; ++n) {
            const RevolvedMode* m = lowest(ring.modes, "bending", n);
            ASSERT_NE(m, nullptr) << n;
            const double ei = ringFrequency(n, mat.youngsModulus * h * t * t * t / 12, mat.density * h * t, rm);
            const double di = ringFrequency(n, mat.youngsModulus * h * t * t * t / (12 * (1 - mat.poissonsRatio * mat.poissonsRatio)),
                                            mat.density * h * t, rm);
            std::printf("ring n %d: %.2f Hz against E I %.2f Hz (%+.3f %%), D %.2f Hz (%+.3f %%)\n", n, m->frequency, ei,
                        100 * (m->frequency / ei - 1), di, 100 * (m->frequency / di - 1));
            EXPECT_NEAR(m->frequency / ei, 1.0, 0.01) << n;
            EXPECT_GT(std::abs(m->frequency / di - 1.0), 0.04) << n;
            EXPECT_GE(m->partner, 0) << n;  // a degenerate pair
        }
    }
    {
        // 64 elements around: each about five wall thicknesses long. At 32 around (ten thicknesses) the
        // 20-node elements stiffen and the same modes are 12 to 14 % high (REQ-CHAT-20261130-022).
        const double t = 0.002, length = 0.1, rm = r + 0.5 * t;
        RevolvedWall w;
        w.meridian = {{r, 0.0}, {r, 0.5 * length}, {r, length}};
        w.startThickness = w.endThickness = t;
        w.material = mat;
        w.elementsAlong = 6;
        w.elementsAround = 64;
        w.elementsThrough = 2;
        const Wall cylinder = freeWall(w, 20);
        for (int n = 2; n <= 4; ++n) {
            const RevolvedMode* m = lowest(cylinder.modes, "bending", n);
            ASSERT_NE(m, nullptr) << n;
            const double di = ringFrequency(n, mat.youngsModulus * t * t * t / (12 * (1 - mat.poissonsRatio * mat.poissonsRatio)), mat.density * t, rm);
            const double ei = ringFrequency(n, mat.youngsModulus * t * t * t / 12, mat.density * t, rm);
            std::printf("cylinder n %d: %.2f Hz against D %.2f Hz (%+.3f %%), E I %.2f Hz (%+.3f %%)\n", n, m->frequency, di,
                        100 * (m->frequency / di - 1), ei, 100 * (m->frequency / ei - 1));
            EXPECT_NEAR(m->frequency / di, 1.0, 0.005) << n;
            EXPECT_GT(std::abs(m->frequency / ei - 1.0), 0.04) << n;
        }
    }
}

TEST(SingingBowl, TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs)
{
    const auto& m = referenceModes();
    ASSERT_FALSE(m.modes.empty());
    // Free: the six rigid motions first, at zero frequency.
    EXPECT_EQ(m.bodyModes, 6);
    for (int k = 0; k < 6; ++k) {
        EXPECT_EQ(m.modes[size_t(k)].kind, "body") << k;
        EXPECT_LT(m.modes[size_t(k)].frequency, 1.0) << k;
    }
    // Then the singing modes: (2, 0) lowest, each n > 0 a degenerate pair, the (n, 0) rising with n.
    const RevolvedMode& first = m.modes[6];
    EXPECT_EQ(first.kind, "bending");
    EXPECT_EQ(first.nodalDiameters, 2);
    EXPECT_EQ(first.nodalCircles, 0);
    ASSERT_EQ(first.partner, 7);
    EXPECT_NEAR(m.modes[7].frequency / first.frequency, 1.0, 1e-3);
    const auto singing = m.singing();
    ASSERT_GE(singing.size(), 3u);
    for (size_t k = 0; k < singing.size(); ++k) {
        EXPECT_EQ(singing[k]->nodalDiameters, int(k) + 2);
        EXPECT_GE(singing[k]->partner, 0) << k;
        if (k > 0)
            EXPECT_GT(singing[k]->frequency, singing[k - 1]->frequency);
        std::printf("singing mode (%d, 0): %.1f Hz (ratio %.3f)\n", singing[k]->nodalDiameters, singing[k]->frequency,
                    singing[k]->frequency / singing[0]->frequency);
    }
    int withCircles = 0;
    for (const auto& mode : m.modes) {
        std::printf("mode %.1f Hz: %s (%d, %d)%s body %.3f\n", mode.frequency, mode.kind.c_str(), mode.nodalDiameters, mode.nodalCircles,
                    mode.partner >= 0 ? " paired" : "", mode.bodyFraction);
        if (mode.kind != "body")
            EXPECT_LT(mode.bodyFraction, 0.9);
        withCircles += mode.kind == "bending" && mode.nodalCircles >= 1 ? 1 : 0;
    }
    // Modes with nodal circles on the meridian are found among them (the (1, 1) pair), every mode
    // with n > 0 below the last is one of a pair, and the axisymmetric ones (n = 0) are single.
    EXPECT_GE(withCircles, 2);
    for (size_t k = 6; k + 1 < m.modes.size(); ++k) {
        if (m.modes[k].nodalDiameters > 0)
            EXPECT_GE(m.modes[k].partner, 0) << k;
        else
            EXPECT_EQ(m.modes[k].partner, -1) << k;
    }
    // The mass of the wall of revolution, from the mesh, against Pappus's theorem on its cross-section:
    // the meridian and its offset by the local thickness along the outward normal (the wall builds on
    // the convex side), V = 2 pi * the section's first moment about the axis.
    {
        const SingingBowl b = SingingBowl::reference();
        const auto mer = b.meridian();
        const size_t n = mer.size();
        std::vector<double> cum(n, 0.0);
        for (size_t i = 1; i < n; ++i)
            cum[i] = cum[i - 1] + std::hypot(mer[i][0] - mer[i - 1][0], mer[i][1] - mer[i - 1][1]);
        std::vector<std::array<double, 2>> section(mer.begin(), mer.end());
        for (size_t k = n; k-- > 0;) {
            // The vertex normal: the mean of the adjacent segments' (dz, -dr) normals.
            double nr = 0.0, nz = 0.0;
            const auto addSegment = [&](size_t a) {  // the segment from point a to a + 1
                const double dr = mer[a + 1][0] - mer[a][0], dz = mer[a + 1][1] - mer[a][1], len = std::hypot(dr, dz);
                nr += dz / len;
                nz += -dr / len;
            };
            if (k > 0)
                addSegment(k - 1);
            if (k + 1 < n)
                addSegment(k);
            const double len = std::hypot(nr, nz), t = b.bottomThickness + cum[k] / cum.back() * (b.rimThickness - b.bottomThickness);
            section.push_back({std::max(0.0, mer[k][0] + t * nr / len), mer[k][1] + t * nz / len});
        }
        double moment = 0.0;  // the integral of r over the section
        for (size_t i = 0; i < section.size(); ++i) {
            const auto& p = section[i];
            const auto& q = section[(i + 1) % section.size()];
            moment += (p[0] + q[0]) * (p[0] * q[1] - q[0] * p[1]) / 6.0;
        }
        const double volume = 2 * kPi * std::abs(moment);
        std::printf("mass: %.4f kg from the mesh, %.4f kg from the meridian\n", m.mass, b.material.density * volume);
        EXPECT_NEAR(m.mass / (b.material.density * volume), 1.0, 0.01);
    }
    // The default mesh's curved walls (RES-MECH-025): stated, an estimated stiffening of 0.10 %, no warning.
    EXPECT_LT(m.curvedWall.stiffening, 0.002);
    EXPECT_TRUE(m.curvedWall.warning.empty());
    EXPECT_NE(std::find(m.assumptions.begin(), m.assumptions.end(), m.curvedWall.statement), m.assumptions.end());
    const auto j = m.toJson();
    EXPECT_NEAR(j["curvedWall"]["stiffening"].get<double>(), m.curvedWall.stiffening, 1e-15);
    EXPECT_EQ(j["label"], "simulated");
    EXPECT_EQ(j["singing"][0]["n"], 2);
    std::printf("bowl: %.3f kg, %zu nodes, %zu elements\n", m.mass, m.mesh.structure.nodes.size(), m.mesh.structure.elements.size());
}

TEST(SingingBowl, TheSingingFrequenciesChangeLittleWithTheMesh)
{
    // The stated uncertainty: the default mesh (24 x 64 x 2) against one half as fine again along and
    // around (32 x 96 x 2), the singing modes (2, 0) to (4, 0).
    const auto& reference = referenceModes();
    ASSERT_GE(reference.singing().size(), 3u);
    SingingBowl bowl = SingingBowl::reference();
    bowl.elementsAlong = 32;
    bowl.elementsAround = 96;
    auto fine = singingBowlModes(bowl, 16);
    ASSERT_TRUE(fine) << fine.message();
    ASSERT_GE(fine.value().singing().size(), 3u);
    for (size_t k = 0; k < 3; ++k) {
        const double c = reference.singing()[k]->frequency, f = fine.value().singing()[k]->frequency;
        std::printf("(%zu, 0): %.2f Hz, finer %.2f Hz (%+.3f %%)\n", k + 2, c, f, 100 * (f / c - 1));
        EXPECT_LT(f, c * (1 + 1e-9)) << k;  // the finer mesh is softer
        EXPECT_NEAR(f / c, 1.0, 0.003) << k;
    }
    // Coarser meshes are too stiff on the curved wall (RES-MECH-025) and say so: 12 x 32 (the Studio's)
    // about 1.6 % and 8 x 16 about 26 % by the check's estimate, which lies between the rise of the
    // (2, 0) mode and that of the (4, 0) mode (the lowest mode rises least).
    for (const auto& [along, around] : {std::pair{12, 32}, std::pair{8, 16}}) {
        SingingBowl coarse = SingingBowl::reference();
        coarse.elementsAlong = along;
        coarse.elementsAround = around;
        auto c = singingBowlModes(coarse, 16);
        ASSERT_TRUE(c) << c.message();
        ASSERT_GE(c.value().singing().size(), 3u);
        const auto& check = c.value().curvedWall;
        double rise[3];
        for (size_t k = 0; k < 3; ++k)
            rise[k] = c.value().singing()[k]->frequency / reference.singing()[k]->frequency - 1.0;
        std::printf("%d x %d: (2, 0) %+.2f %%, (3, 0) %+.2f %%, (4, 0) %+.2f %%; estimated %+.2f %% (beta %.2f at most)\n", along, around,
                    100 * rise[0], 100 * rise[1], 100 * rise[2], 100 * check.stiffening, check.beta);
        EXPECT_GT(check.stiffening, rise[0]) << along;
        EXPECT_LT(check.stiffening, 1.1 * rise[2]) << along;
        EXPECT_FALSE(check.warning.empty()) << along;
        EXPECT_NE(std::find(c.value().assumptions.begin(), c.value().assumptions.end(), check.warning), c.value().assumptions.end());
    }
}

TEST(SingingBowl, OnASoftCushionTheBowlBouncesSlowlyAndSingsAsWhenFree)
{
    SingingBowl bowl = coarseBowl();
    auto free = singingBowlModes(bowl, 12);
    ASSERT_TRUE(free) << free.message();
    // A cushion on which the bowl would bounce at 20 Hz.
    bowl.support = "cushion";
    bowl.cushionRadius = 0.03;
    bowl.cushionStiffness = free.value().mass * std::pow(2 * kPi * 20.0, 2);
    bowl.cushionLateralRatio = 0.3;
    auto cushioned = singingBowlModes(bowl, 12);
    ASSERT_TRUE(cushioned) << cushioned.message();
    const auto& c = cushioned.value();
    EXPECT_GT(c.springs, 0);
    EXPECT_NEAR(c.bounceFrequency, 20.0, 1e-9);
    EXPECT_EQ(c.bodyModes, 6);
    // Its body modes are no longer at zero: one of them is the bounce, at sqrt(k / M).
    double nearest = 1e300;
    for (int k = 0; k < 6; ++k) {
        EXPECT_GT(c.modes[size_t(k)].frequency, 0.5) << k;
        nearest = std::min(nearest, std::abs(c.modes[size_t(k)].frequency / 20.0 - 1.0));
    }
    EXPECT_LT(nearest, 0.02);
    // The singing modes hardly notice a cushion this soft.
    const double f2free = free.value().singing()[0]->frequency, f2 = c.singing()[0]->frequency;
    std::printf("on the cushion: (2, 0) %.2f Hz against %.2f Hz free (%+.4f %%); body modes", f2, f2free, 100 * (f2 / f2free - 1));
    for (int k = 0; k < 6; ++k)
        std::printf(" %.2f", c.modes[size_t(k)].frequency);
    std::printf(" Hz\n");
    EXPECT_NEAR(f2 / f2free, 1.0, 0.002);
}

TEST(SingingBowl, TheRimResponsePeaksAtTheSingingModeAndItsPowerBalances)
{
    const SingingBowl bowl = coarseBowl();
    auto modes = singingBowlModes(bowl, 12);
    ASSERT_TRUE(modes) << modes.message();
    const double f2 = modes.value().singing()[0]->frequency;
    SingingBowlResponseOptions o;
    o.frequencies = {0.5 * f2, 0.995 * f2, f2, 1.005 * f2};
    o.force = 1.0;
    auto direct = singingBowlResponse(bowl, o);
    ASSERT_TRUE(direct) << direct.message();
    const auto& r = direct.value();
    // The peak is at the (2, 0) mode, where the loss factor alone limits it.
    size_t peak = 0;
    for (size_t i = 0; i < r.frequencies.size(); ++i)
        if (std::abs(r.atDrive[i]) > std::abs(r.atDrive[peak]))
            peak = i;
    EXPECT_EQ(peak, 2u);
    EXPECT_GT(std::abs(r.atDrive[2]) / std::abs(r.atDrive[0]), 50.0);
    // The (2, 0) shape: a node 45 degrees round, the opposite motion at 90.
    EXPECT_LT(std::abs(r.at45[2]) / std::abs(r.atDrive[2]), 0.05);
    EXPECT_NEAR(std::abs(r.at90[2]) / std::abs(r.atDrive[2]), 1.0, 0.05);
    EXPECT_LT((r.at90[2] / r.atDrive[2]).real(), 0.0);
    // The steady state: the force's mean power is the damping's dissipation.
    for (size_t i = 0; i < r.frequencies.size(); ++i) {
        EXPECT_GT(r.inputPower[i], 0.0) << i;
        EXPECT_NEAR(r.dissipated[i] / r.inputPower[i], 1.0, 1e-6) << i;
    }
    // Modal superposition of the lowest 40 modes agrees where the singing mode dominates.
    o.method = mechanics::HarmonicMethod::Modal;
    o.modeCount = 40;
    auto modal = singingBowlResponse(bowl, o);
    ASSERT_TRUE(modal) << modal.message();
    for (size_t i = 1; i <= 3; ++i) {
        std::printf("rim at %.2f Hz: direct %.4e m, modal %.4e m (%+.3f %%), input %.4e W\n", r.frequencies[i], std::abs(r.atDrive[i]),
                    std::abs(modal.value().atDrive[i]), 100 * (std::abs(modal.value().atDrive[i]) / std::abs(r.atDrive[i]) - 1), r.inputPower[i]);
        EXPECT_NEAR(std::abs(modal.value().atDrive[i]) / std::abs(r.atDrive[i]), 1.0, 0.02) << i;
    }
    EXPECT_EQ(r.toJson()["label"], "simulated");
    // On a soft cushion the singing mode answers as when free, and the power still balances: the
    // cushion stores energy but takes none.
    SingingBowl cushioned = bowl;
    cushioned.support = "cushion";
    cushioned.cushionRadius = 0.03;
    cushioned.cushionStiffness = modes.value().mass * std::pow(2 * kPi * 20.0, 2);
    SingingBowlResponseOptions at;
    at.frequencies = {f2};
    auto onCushion = singingBowlResponse(cushioned, at);
    ASSERT_TRUE(onCushion) << onCushion.message();
    std::printf("rim at %.2f Hz on the cushion: %.4e m (free %.4e m)\n", f2, std::abs(onCushion.value().atDrive[0]), std::abs(r.atDrive[2]));
    EXPECT_NEAR(std::abs(onCushion.value().atDrive[0]) / std::abs(r.atDrive[2]), 1.0, 0.02);
    EXPECT_NEAR(onCushion.value().dissipated[0] / onCushion.value().inputPower[0], 1.0, 1e-6);
}

TEST(SingingBowl, WhatCannotBeABowlIsRefusedAndABowlIsWrittenAndRead)
{
    SingingBowl ok = SingingBowl::reference();
    ASSERT_TRUE(ok.validate());
    auto again = SingingBowl::fromJson(ok.toJson());
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().toJson(), ok.toJson());
    const auto refused = [](SingingBowl b) { return !b.validate(); };
    SingingBowl b = ok;
    b.baseRadius = b.rimRadius;
    EXPECT_TRUE(refused(b));
    b = ok;
    b.rimThickness = 0.0;
    EXPECT_TRUE(refused(b));
    b = ok;
    b.profile = {{0.01, 0.0}, {0.05, 0.01}, {0.09, 0.07}};  // open at the bottom
    EXPECT_TRUE(refused(b));
    b = ok;
    b.elementsThrough = 0;
    EXPECT_TRUE(refused(b));
    b.elementsThrough = 1;  // enough: more through the wall do not lessen the curved wall's stiffening (RES-MECH-025)
    EXPECT_FALSE(refused(b));
    b = ok;
    b.elementsAround = 36;
    EXPECT_TRUE(refused(b));
    b = ok;
    b.support = "table";
    EXPECT_TRUE(refused(b));
    b = ok;
    b.support = "cushion";
    EXPECT_TRUE(refused(b));  // no stiffness
    b = ok;
    b.bottomThickness = 0.05;
    EXPECT_TRUE(refused(b));
    EXPECT_FALSE(singingBowlModes(ok, 0));
    SingingBowlResponseOptions o;
    EXPECT_FALSE(singingBowlResponse(ok, o));  // no frequency
    o.frequencies = {100.0};
    o.direction = "upwards";
    EXPECT_FALSE(singingBowlResponse(ok, o));
    EXPECT_FALSE(SingingBowl::fromJson({{"format", "resonant.hand-bell"}}));
}


TEST(SingingBowl, ASolidModelsSpringsActOnItsTranslationsOnly)
{
    // The cushion's springs on a solid model (REQ-CHAT-20261130-011): the assembled stiffness and the
    // internal forces see k along the spring's direction on the node's translations; a rotational
    // stiffness, which a solid's node has no dof for, is refused.
    RevolvedWall w;
    w.meridian = {{0.05, 0.0}, {0.05, 0.01}, {0.05, 0.02}};
    w.startThickness = w.endThickness = 0.004;
    w.material = bronze();
    w.elementsAlong = 2;
    w.elementsAround = 16;
    auto body = revolvedWallBody(w);
    ASSERT_TRUE(body) << body.message();
    auto mesh = mechanics::meshLayeredBody(body.value(), {});
    ASSERT_TRUE(mesh) << mesh.message();
    auto model = mesh.value().structure;
    const double k = 1.0e5;
    mechanics::NodeSpring spring;
    spring.a = 0;
    spring.direction = Vec3::UnitZ();
    spring.stiffness = k;
    const auto before = mechanics::assemble(model);
    model.springs.push_back(spring);
    ASSERT_TRUE(model.validate());
    const auto after = mechanics::assemble(model);
    const Eigen::SparseMatrix<double> added = after.stiffness - before.stiffness;
    const auto z = Eigen::Index(after.map.free[model.dof(0, 2)]);
    ASSERT_GE(z, 0);
    EXPECT_NEAR(added.coeff(z, z), k, 1e-6 * k);
    EXPECT_NEAR(added.norm(), k, 1e-6 * k);  // nothing else
    Eigen::VectorXd u = Eigen::VectorXd::Zero(Eigen::Index(model.dofCount()));
    u(Eigen::Index(model.dof(0, 2))) = 1e-6;
    u(Eigen::Index(model.dof(0, 0))) = 2e-6;  // across the spring: no force from it
    const Eigen::VectorXd withSpring = mechanics::internalForces(model, u);
    model.springs.clear();
    const Eigen::VectorXd without = mechanics::internalForces(model, u);
    EXPECT_NEAR((withSpring - without)(Eigen::Index(model.dof(0, 2))), k * 1e-6, 1e-9);
    EXPECT_NEAR((withSpring - without).norm(), k * 1e-6, 1e-9);
    spring.rotational = 10.0;
    model.springs = {spring};
    const Status refused = model.validate();
    EXPECT_FALSE(refused);
    EXPECT_NE(refused.message().find("translations only"), std::string::npos) << refused.message();
}
