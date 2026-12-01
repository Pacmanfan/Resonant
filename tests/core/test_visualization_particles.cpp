// Particle views (REQ-CHAT-20261128-016, RES-VIS-026, RES-VIS-027, RES-VIS-029, ADR-000257): the
// instant shown (a recorded frame, or linear interpolation only when the metadata allows it),
// colour, size, opacity by density and direction encodings with their units, trails from the
// recorded frames, the display limit, inspection with every attribute, and picking by a ray.
#include "visualization/ParticleEncoding.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

// n particles moving with velocity (i, 0, 0) from (0, i, 0), recorded at t = 0, 1, 2 s.
ParticleDataset moving(int n, Interpolation interpolation)
{
    ParticleDataset p;
    p.id = p.name = "moving";
    p.metadata.sourceSolver = "test.closed-form";
    p.metadata.sourceResult = "test";
    p.metadata.quantity = {"position", "position", "m"};
    p.metadata.time.kind = TimeKind::Series;
    p.metadata.time.origin = "the start";
    p.metadata.resolution = "test";
    p.metadata.computedPrecision = "double";
    p.metadata.provenance = Provenance::Synthetic;
    p.metadata.interpolation = interpolation;
    p.metadata.declareUnknown("uncertainty", "constructed");
    ParticleAttribute velocity;
    velocity.quantity = {"velocity", "velocity", "m/s"};
    velocity.layout = ComponentLayout::vector();
    ParticleAttribute mass;
    mass.quantity = {"mass", "mass", "kg"};
    std::vector<double> m;
    for (int i = 0; i < n; ++i)
        m.push_back(1.0 + i);
    mass.frames.push_back({ValueView::own(m)});
    ParticleAttribute species;
    species.quantity = {"species", "species", "1"};
    species.categories = {"Ar", "Kr"};
    std::vector<std::int32_t> s;
    for (int i = 0; i < n; ++i)
        s.push_back(i % 2);
    species.frames.push_back({ValueView::own(s)});
    for (int f = 0; f < 3; ++f) {
        ParticleFrame frame;
        frame.time = f;
        frame.count = static_cast<std::size_t>(n);
        std::vector<double> x, y, z, vx, vy, vz;
        for (int i = 0; i < n; ++i) {
            x.push_back(static_cast<double>(i) * f);
            y.push_back(i);
            z.push_back(0.0);
            vx.push_back(i);
            vy.push_back(0.0);
            vz.push_back(0.0);
        }
        frame.position = {ValueView::own(x), ValueView::own(y), ValueView::own(z)};
        p.frames.push_back(frame);
        velocity.frames.push_back({ValueView::own(vx), ValueView::own(vy), ValueView::own(vz)});
    }
    p.attributes = {velocity, mass, species};
    return p;
}

bool noted(const ParticleView& v, const std::string& text)
{
    for (const std::string& n : v.notes)
        if (n.find(text) != std::string::npos)
            return true;
    return false;
}

}  // namespace

TEST(VisualizationParticles, TheInstantShownIsARecordedFrameUnlessInterpolationIsAllowed)
{
    const ParticleDataset recorded = moving(4, Interpolation::None);
    ASSERT_TRUE(recorded.validate()) << recorded.validate().message();
    auto at = particleView(recorded, 1.6);
    ASSERT_TRUE(at) << at.message();
    EXPECT_FALSE(at.value().interpolated);
    EXPECT_EQ(at.value().frame, 1u);
    EXPECT_DOUBLE_EQ(at.value().time, 1.0);
    EXPECT_DOUBLE_EQ(at.value().positions[3].x(), 3.0);  // particle 3 at t = 1
    EXPECT_TRUE(noted(at.value(), "recorded frame t = 1 s"));
    const ParticleDataset linear = moving(4, Interpolation::Linear);
    auto between = particleView(linear, 1.6);
    ASSERT_TRUE(between);
    EXPECT_TRUE(between.value().interpolated);
    EXPECT_DOUBLE_EQ(between.value().positions[3].x(), 3.0 * 1.6);
    // Reverse playback reads earlier frames: the view at 0.5 s comes from frame 0.
    auto earlier = particleView(recorded, 0.5);
    ASSERT_TRUE(earlier);
    EXPECT_EQ(earlier.value().frame, 0u);
    EXPECT_TRUE(noted(at.value(), "simulated particles"));
}

TEST(VisualizationParticles, EncodingsMapAttributesWithTheirUnits)
{
    const ParticleDataset p = moving(4, Interpolation::None);
    ParticleEncoding e;
    e.color = "velocity";  // a vector: its magnitude
    e.size = "mass";
    e.radius = 0.1;
    e.direction = "velocity";
    auto v = particleView(p, 2.0, e);
    ASSERT_TRUE(v) << v.message();
    EXPECT_EQ(v.value().colorUnit, "m/s");
    EXPECT_EQ(v.value().sizeUnit, "kg");
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_DOUBLE_EQ(v.value().colorValues[i], static_cast<double>(i));
        EXPECT_NEAR(v.value().radii[i], 0.2 * (1.0 + i) / 4.0, 1e-12);  // the largest (4 kg) is twice the radius
    }
    EXPECT_EQ(v.value().directions[0], Vec3::Zero());  // particle 0 is at rest
    EXPECT_EQ(v.value().directions[2], Vec3::UnitX());
    EXPECT_TRUE(noted(v.value(), "1 particle(s) at rest have no direction"));
    // Species: categories.
    ParticleEncoding byType;
    byType.color = "species";
    auto t = particleView(p, 0.0, byType);
    ASSERT_TRUE(t);
    EXPECT_EQ(t.value().categories, (std::vector<std::string>{"Ar", "Kr"}));
    EXPECT_EQ(t.value().colorValues[3], 1.0);
    // Missing attributes and a categorical size are refused.
    byType.size = "species";
    EXPECT_FALSE(particleView(p, 0.0, byType));
    ParticleEncoding missing;
    missing.color = "charge";
    EXPECT_FALSE(particleView(p, 0.0, missing));
}

TEST(VisualizationParticles, OpacityByDensityTrailsAndTheDisplayLimit)
{
    // A tight cluster of 9 particles and one far away.
    ParticleDataset p = moving(1, Interpolation::None);
    p.attributes.clear();
    p.metadata.time.kind = TimeKind::Static;
    p.frames.resize(1);
    std::vector<double> x, y, z;
    for (int i = 0; i < 9; ++i) {
        x.push_back(0.01 * (i % 3));
        y.push_back(0.01 * (i / 3));
        z.push_back(0.0);
    }
    x.push_back(5.0);
    y.push_back(5.0);
    z.push_back(0.0);
    p.frames[0].count = 10;
    p.frames[0].position = {ValueView::own(x), ValueView::own(y), ValueView::own(z)};
    ASSERT_TRUE(p.validate()) << p.validate().message();
    ParticleEncoding e;
    e.radius = 0.01;
    e.opacityByDensity = true;
    auto v = particleView(p, 0.0, e);
    ASSERT_TRUE(v) << v.message();
    EXPECT_NEAR(v.value().opacities[4], 1.0 / std::sqrt(9.0), 1e-12);  // the centre of the cluster: 8 neighbours within 0.04 m
    EXPECT_DOUBLE_EQ(v.value().opacities[9], 1.0);                       // alone
    // Trails of the recorded frames (persistent identity).
    const ParticleDataset m = moving(3, Interpolation::None);
    ParticleEncoding trails;
    trails.trailFrames = 5;
    auto t = particleView(m, 2.0, trails);
    ASSERT_TRUE(t);
    ASSERT_EQ(t.value().trails.size(), 3u);
    EXPECT_EQ(t.value().trails[2].size(), 3u);
    EXPECT_DOUBLE_EQ(t.value().trails[2].front().x(), 0.0);
    EXPECT_DOUBLE_EQ(t.value().trails[2].back().x(), 4.0);
    ParticleDataset unordered = m;
    unordered.persistentIdentity = false;
    EXPECT_FALSE(particleView(unordered, 2.0, trails));
    // A display limit keeps every n-th particle and says so.
    const ParticleDataset many = moving(100, Interpolation::None);
    ParticleEncoding limit;
    limit.maximumParticles = 30;
    auto l = particleView(many, 0.0, limit);
    ASSERT_TRUE(l);
    EXPECT_EQ(l.value().positions.size(), 25u);  // every 4th
    EXPECT_TRUE(noted(l.value(), "every 4th particle drawn: 25 of 100"));
}

TEST(VisualizationParticles, InspectionReadsEveryAttributeAndARayPicksTheFrontParticle)
{
    const ParticleDataset p = moving(4, Interpolation::None);
    auto in = inspectParticle(p, 2, 3);
    ASSERT_TRUE(in) << in.message();
    EXPECT_EQ(in.value().position, Vec3(6, 3, 0));
    ASSERT_EQ(in.value().attributes.size(), 3u);
    EXPECT_EQ(in.value().attributes[0].values, (std::vector<double>{3, 0, 0}));
    EXPECT_EQ(in.value().attributes[0].unit, "m/s");
    EXPECT_EQ(in.value().attributes[1].values.front(), 4.0);
    EXPECT_EQ(in.value().attributes[2].category, "Kr");
    EXPECT_FALSE(inspectParticle(p, 2, 9));
    // A ray along +x at y = 2 meets particle 2 (at (4, 2, 0) at t = 2) and nothing else.
    ParticleEncoding e;
    e.radius = 0.1;
    auto v = particleView(p, 2.0, e);
    ASSERT_TRUE(v);
    EXPECT_EQ(pickParticle(v.value(), Vec3(-10, 2.05, 0), Vec3(1, 0, 0), 0.0), std::optional<std::size_t>(2));
    EXPECT_FALSE(pickParticle(v.value(), Vec3(-10, 2.5, 0), Vec3(1, 0, 0), 0.0));
    EXPECT_FALSE(pickParticle(v.value(), Vec3(10, 2.0, 0), Vec3(1, 0, 0), 0.0));  // behind the ray's origin
}
