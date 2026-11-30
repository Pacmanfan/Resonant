// Frame models with end releases, point masses, discrete springs, reactions and linear
// buckling (REQ-CHAT-20261128-136, RES-PGM-021, -022), against closed forms.
#include "mechanics/Analyses.h"
#include "mechanics/Buckling.h"
#include "mechanics/StructuralModel.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::mechanics;

namespace {

constexpr double pi = std::numbers::pi;

ElasticMaterial steel()
{
    ElasticMaterial m;
    m.name = "steel";
    m.density = 7850;
    m.youngsModulus = 200e9;
    m.poissonsRatio = 0.3;
    return m;
}

Section circle(double r)
{
    Section s;
    s.area = pi * r * r;
    s.iy = s.iz = pi * std::pow(r, 4) / 4;
    s.torsion = s.polar = pi * std::pow(r, 4) / 2;
    s.cy = s.cz = r;
    s.circular = true;
    return s;
}

// A straight frame along x from 0 to L in n elements, in the x-y plane (z, rx, ry held).
StructuralModel line(double L, int n, double r = 0.01)
{
    StructuralModel m;
    m.kind = ElementKind::Frame;
    m.materials.push_back(steel());
    m.sections.push_back(circle(r));
    for (int i = 0; i <= n; ++i)
        m.nodes.push_back(Vec3(L * i / n, 0, 0));
    for (int i = 0; i < n; ++i) {
        Element e;
        e.nodes[0] = i;
        e.nodes[1] = i + 1;
        e.up = Vec3::UnitY();
        m.elements.push_back(e);
    }
    m.fixed.assign(m.nodes.size(), 0);
    for (size_t i = 0; i < m.nodes.size(); ++i)
        m.fixed[i] |= (1u << 2) | (1u << 3) | (1u << 4);
    return m;
}

ForceInput force(const StructuralModel& m, size_t node, const Vec3& f)
{
    ForceInput in;
    in.pattern = forcePattern(m, node, f.normalized());
    in.amplitude = f.norm();
    return in;
}

}  // namespace

TEST(FrameReleases, APinJointedTrussCarriesAxialForcesOnly)
{
    // Two bars from supports at (-a, 0) and (a, 0) to an apex at (0, h), pinned at every end, a
    // load P down at the apex: N = -P / (2 sin t), the apex moves down by P L / (2 E A sin^2 t).
    constexpr double a = 0.4, h = 0.3, P = 1000.0;
    StructuralModel m;
    m.kind = ElementKind::Frame;
    m.materials.push_back(steel());
    m.sections.push_back(circle(0.005));
    m.nodes = {Vec3(-a, 0, 0), Vec3(0, h, 0), Vec3(a, 0, 0)};
    for (int i = 0; i < 2; ++i) {
        Element e;
        e.nodes[0] = i == 0 ? 0 : 2;
        e.nodes[1] = 1;
        e.up = Vec3::UnitY();
        m.elements.push_back(e);
        m.releases.push_back({i, {0x20, 0x20}});  // the rotation about local z free at both ends
    }
    m.fixed.assign(3, 0);
    for (auto& f : m.fixed)
        f |= (1u << 2) | (1u << 3) | (1u << 4);
    m.fixed[0] |= 0x3;  // pinned supports
    m.fixed[2] |= 0x3;
    m.fixed[1] |= (1u << 5);  // the apex's own rotation carries nothing: held
    m.fixed[0] |= (1u << 5);
    m.fixed[2] |= (1u << 5);
    ASSERT_TRUE(m.validate().ok());
    const SystemMatrices sys = assemble(m);
    auto st = solveStatic(m, sys, {force(m, 1, Vec3(0, -P, 0))});
    ASSERT_TRUE(st.ok()) << st.message();
    const double L = std::hypot(a, h), sinT = h / L;
    const double E = 200e9, A = pi * 0.005 * 0.005;
    EXPECT_NEAR(m.translation(st.value().displacement, 1).y(), -P * L / (2 * E * A * sinT * sinT), 1e-12);
    for (const Element& e : m.elements)
        EXPECT_NEAR(frameAxialForce(m, e, st.value().displacement), -P / (2 * sinT), 1e-6);
    // No bending: the stress is the axial stress.
    EXPECT_NEAR(elementStress(m, m.elements[0], st.value().displacement).maxNormal, P / (2 * sinT) / A, 1e-3);
    // The reactions carry the load: P / 2 up at each support.
    const Eigen::VectorXd f = internalForces(m, st.value().displacement);
    EXPECT_NEAR(f(static_cast<Eigen::Index>(m.dof(0, 1))), P / 2, 1e-6);
    EXPECT_NEAR(f(static_cast<Eigen::Index>(m.dof(2, 1))), P / 2, 1e-6);
}

TEST(FrameReleases, ATipSpringAndATipMassAreDiscreteElementsOfTheFrame)
{
    constexpr double L = 0.5, P = 10.0, k = 2e4;
    StructuralModel m = line(L, 8);
    m.fixed[0] |= 0x3F;  // clamped root
    const double E = 200e9, I = pi * std::pow(0.01, 4) / 4;
    m.springs.push_back({8, -1, Vec3::UnitY(), k, 0.0, "tip spring"});
    ASSERT_TRUE(m.validate().ok());
    auto st = solveStatic(m, assemble(m), {force(m, 8, Vec3(0, -P, 0))});
    ASSERT_TRUE(st.ok());
    // The spring in parallel with the cantilever's tip stiffness 3 E I / L^3.
    EXPECT_NEAR(m.translation(st.value().displacement, 8).y(), -P / (k + 3 * E * I / (L * L * L)), 1e-12);
    // The spring's reaction is part of the internal forces at the tip.
    // A heavy tip mass: the fundamental is sqrt(k_tip / (M + 33/140 m_beam)) / 2 pi (Rayleigh).
    StructuralModel mass = line(L, 8);
    mass.fixed[0] |= 0x3F;
    const double beam = 7850 * pi * 0.01 * 0.01 * L, M = 100 * beam;
    mass.pointMasses.push_back({8, M, Vec3::Zero(), "tip mass"});
    for (auto& f : mass.fixed)
        f |= (1u << 0);  // bending in y only
    ASSERT_TRUE(mass.validate().ok());
    auto modes = solveModal(mass, assemble(mass), 1);
    ASSERT_TRUE(modes.ok()) << modes.message();
    const double expected = std::sqrt(3 * E * I / (L * L * L) / (M + 33.0 / 140 * beam)) / (2 * pi);
    EXPECT_NEAR(modes.value().modes.front().frequencyHz, expected, 1e-3 * expected);
    EXPECT_NEAR(mass.totalMass(), beam + M, 1e-12);
    // Invalid discrete elements are refused.
    StructuralModel bad = line(L, 2);
    bad.springs.push_back({0, 0, Vec3::Zero(), 1.0, 0.0, ""});
    EXPECT_FALSE(bad.validate().ok());
    bad.springs.clear();
    bad.releases.push_back({5, {0x20, 0}});
    EXPECT_FALSE(bad.validate().ok());
    bad.releases = {{0, {0x01, 0}}};  // a translation is not a release
    EXPECT_FALSE(bad.validate().ok());
}

TEST(FrameReleases, ColumnsBuckleAtTheEulerLoads)
{
    constexpr double L = 1.0, P = 100.0;
    const double E = 200e9, I = pi * std::pow(0.01, 4) / 4;
    // A cantilever column, its free end pushed along the axis: P_cr = pi^2 E I / (4 L^2).
    StructuralModel cantilever = line(L, 10);
    cantilever.fixed[0] |= 0x3F;
    for (auto& f : cantilever.fixed)
        f |= (1u << 2) | (1u << 3) | (1u << 4);
    const SystemMatrices sys = assemble(cantilever);
    auto st = solveStatic(cantilever, sys, {force(cantilever, 10, Vec3(-P, 0, 0))});
    ASSERT_TRUE(st.ok());
    auto b = solveBuckling(cantilever, sys, st.value().displacement, 2);
    ASSERT_TRUE(b.ok()) << b.message();
    const double euler = pi * pi * E * I / (4 * L * L);
    EXPECT_NEAR(b.value().modes.front().loadFactor * P, euler, 1e-4 * euler);
    // A pin-ended column: pi^2 E I / L^2; braced at mid-height by a stiff spring: 4 pi^2 E I / L^2.
    StructuralModel pinned = line(L, 10);
    pinned.fixed[0] |= 0x3 | (1u << 3);  // translations and twist held at the base
    pinned.fixed[10] |= 0x2;             // the top slides along the axis only
    const SystemMatrices psys = assemble(pinned);
    auto pst = solveStatic(pinned, psys, {force(pinned, 10, Vec3(-P, 0, 0))});
    ASSERT_TRUE(pst.ok()) << pst.message();
    auto pb = solveBuckling(pinned, psys, pst.value().displacement, 1);
    ASSERT_TRUE(pb.ok()) << pb.message();
    EXPECT_NEAR(pb.value().modes.front().loadFactor * P, pi * pi * E * I / (L * L), 1e-4 * pi * pi * E * I / (L * L));
    StructuralModel braced = pinned;
    braced.springs.push_back({5, -1, Vec3::UnitY(), 1e3 * 16 * pi * pi * E * I / (L * L * L), 0.0, "brace"});
    const SystemMatrices bsys = assemble(braced);
    auto bst = solveStatic(braced, bsys, {force(braced, 10, Vec3(-P, 0, 0))});
    ASSERT_TRUE(bst.ok());
    auto bb = solveBuckling(braced, bsys, bst.value().displacement, 1);
    ASSERT_TRUE(bb.ok());
    EXPECT_NEAR(bb.value().modes.front().loadFactor * P, 4 * pi * pi * E * I / (L * L), 1e-2 * 4 * pi * pi * E * I / (L * L));
    // A load in tension cannot buckle the column.
    auto tension = solveStatic(pinned, psys, {force(pinned, 10, Vec3(P, 0, 0))});
    ASSERT_TRUE(tension.ok());
    EXPECT_FALSE(solveBuckling(pinned, psys, tension.value().displacement, 1).ok());
}
