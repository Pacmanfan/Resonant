// Wave redirection in the full-wave solver (RES-META-024, Prompt 31 section 5.4): a plane wave sent at an
// oblique angle by a line of delayed sources; the incident, reflected and transmitted directions taken from
// the computed fields by their angular spectra. A rigid wall reflects at the mirror angle; a slab of a faster
// fluid bends the wave inside it as Snell's law says and passes it on in its first direction. The
// tangential wavenumber that the source imposes is what these laws conserve, so the expected directions
// are exact; the measured ones differ by the finite beam and the lines' windows.
#include "fdtd/FocusExperiment.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kDeg = kPi / 180.0;
constexpr double kF = 4000.0;

StructureMaterial fluid(const std::string& id, double density, double speed)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("fast", 2.0, 500.0)})
        m.byId.emplace(s.id, s);
    return m;
}

MeasureRegion circle(const std::string& label, const Vec3& centre, double radius)
{
    MeasureRegion r;
    r.label = label;
    r.centre = centre;
    r.radius = radius;
    return r;
}

// A layer of `thickness` across the whole height of a 0.9 m x 2 m region, its front face at x = 0.45 m.
Assembly layer(double thickness, const std::string& material, const std::string& treatment)
{
    Assembly a;
    a.cell.lattice = Lattice::rectangular(thickness, 2.0);
    a.cell.matrixMaterialId = "air";
    CellRegion r;
    r.id = "layer";
    r.role = RegionRole::Layer;
    r.shape.kind = ShapeKind::Slab;
    r.shape.axis = 0;
    r.shape.from = 0.0;
    r.shape.to = 1.0;
    r.materialId = material;
    r.treatment = treatment;
    a.cell.regions.push_back(r);
    a.counts = {1, 1, 1};
    a.origin = Vec3(0.45, 0.0, 0.0);
    return a;
}

fdtd::FocusOptions oblique(double angle)
{
    fdtd::FocusOptions o;
    o.frequencyHz = kF;
    o.regionMin = Vec3(0.0, 0.0, 0.0);
    o.regionMax = Vec3(0.9, 2.0, 0.0);
    o.sourcePosition = Vec3(0.05, 1.0, 0.0);
    o.incidenceAngle = angle;
    o.background = fluid("air", 1.2, 343.0);
    o.target = circle("target", Vec3(0.8, 1.0, 0.0), 0.05);
    o.reference = circle("reference", Vec3(0.3, 1.0, 0.0), 0.05);
    return o;
}

}  // namespace

TEST(WaveRedirection, ARigidWallReflectsAnObliqueWaveAtTheMirrorAngle)
{
    for (double angle : {20.0, -35.0}) {
        const auto run = fdtd::focusingResponse(layer(0.02, "air", "rigid"), materials(), oblique(angle * kDeg));
        ASSERT_TRUE(run) << run.message();
        EXPECT_LT(run.value().steadiness, 0.05);
        // Lines 0.8 m long (9.3 wavelengths: a resolution of 6 degrees) across the middle of the 2 m beam,
        // between the source and the wall and behind the wall. The beam moves sideways by up to 0.4 m on
        // its way: its edges, where it diffracts, stay outside the lines.
        const auto r = fdtd::redirection(run.value(), 0.3, 0.6, 0.6, 1.4);
        ASSERT_TRUE(r) << r.message();
        // Measured within 0.005 degrees (incident) and 0.08 degrees (reflected).
        EXPECT_NEAR(r.value().incidentDirection / kDeg, angle, 0.3) << angle;
        ASSERT_TRUE(r.value().hasReflected);
        // Law of reflection: the tangential wavenumber is kept and the normal one reversed.
        EXPECT_NEAR(r.value().reflectedDirection / kDeg, (angle > 0 ? 180.0 : -180.0) - angle, 0.3) << angle;
        // A rigid wall sends back all that reaches it, and the span lies inside the reflected beam: 1.002
        // measured.
        EXPECT_NEAR(r.value().reflectedShare, 1.0, 0.02) << angle;
        // Nothing passes the wall inside the span.
        EXPECT_LT(r.value().transmittedShare, 0.01) << angle;
        EXPECT_FALSE(r.value().toJson()["reflectedDirectionDeg"].is_null());
    }
}

TEST(WaveRedirection, AFasterSlabBendsTheWaveBySnellsLawAndPassesItOnInItsFirstDirection)
{
    // A slab 0.1 m thick at x = 0.45 m. Every internal round trip sends out a copy of the beam shifted by
    // 2 t tan(t2) = 0.16 m along y with a fifth of the amplitude: on the lines' span (0.8 to 1.6 m) the
    // edges of the copies lie below 0.5 % of the field, so the span sees plane waves.
    const double angle = 25.0 * kDeg;
    const auto run = fdtd::focusingResponse(layer(0.1, "fast", "material"), materials(), oblique(angle));
    ASSERT_TRUE(run) << run.message();
    const fdtd::FocusResult& m = run.value();
    const auto r = fdtd::redirection(m, 0.3, 0.7, 0.8, 1.6);
    ASSERT_TRUE(r) << r.message();
    EXPECT_NEAR(r.value().incidentDirection / kDeg, 25.0, 0.3);
    // Behind a parallel slab the wave leaves at the angle it came in (0.025 degrees off, measured).
    ASSERT_TRUE(r.value().hasTransmitted);
    EXPECT_NEAR(r.value().transmittedDirection / kDeg, 25.0, 0.3);
    EXPECT_NEAR(r.value().reflectedDirection / kDeg, 155.0, 0.3);  // 0.08 degrees off
    // Inside the slab: sin(t2) = (c2 / c1) sin(t1). The line there holds the forward and the backward
    // wave of the slab; both have the same tangential wavenumber and so the same angle from the normal.
    const int column = static_cast<int>(std::floor((0.5 - m.origin.x()) / m.dx));
    std::vector<Complex> inside;
    for (int j = 0; j < m.ny; ++j) {
        const double y = m.origin.y() + (j + 0.5) * m.dx;
        if (y >= 0.8 && y <= 1.6)
            inside.push_back(m.field[static_cast<size_t>(column) + static_cast<size_t>(m.nx) * static_cast<size_t>(j)]);
    }
    const auto s = angularSpectrum(inside, m.dx, kF, 2.0, 500.0);
    ASSERT_TRUE(s) << s.message();
    EXPECT_NEAR(s.value().dominantAngle / kDeg, std::asin(500.0 / 343.0 * std::sin(angle)) / kDeg, 0.3);  // 38.03; 0.12 off
}

TEST(WaveRedirection, WhatCannotBeMeasuredIsRefused)
{
    fdtd::FocusOptions o = oblique(85.0 * kDeg);
    EXPECT_FALSE(fdtd::focusingResponse(layer(0.02, "air", "rigid"), materials(), o));
    o = oblique(10.0 * kDeg);
    o.source = "point";
    EXPECT_FALSE(fdtd::focusingResponse(layer(0.02, "air", "rigid"), materials(), o));
    o = oblique(10.0 * kDeg);
    o.referenceRun = false;
    const auto run = fdtd::focusingResponse(layer(0.02, "air", "rigid"), materials(), o);
    ASSERT_TRUE(run) << run.message();
    EXPECT_FALSE(fdtd::redirection(run.value(), 0.3, 0.6, 0.6, 1.4));  // no reference run: no incident wave
    o.referenceRun = true;
    const auto full = fdtd::focusingResponse(layer(0.1, "fast", "material"), materials(), o);
    ASSERT_TRUE(full) << full.message();
    EXPECT_FALSE(fdtd::redirection(full.value(), 0.3, 0.5, 0.6, 1.4));  // the downstream line lies in the slab
    EXPECT_FALSE(fdtd::redirection(full.value(), 0.3, 0.8, 0.6, 0.61));  // too short
    EXPECT_FALSE(fdtd::redirection(full.value(), 0.3, 0.8, -0.5, 1.4));  // outside the region
}
