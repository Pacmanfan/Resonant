// Replication (REQ-CHAT-20261206-027, RES-OFAB-005): a chain inverts and restores the relief,
// shrinks it (the period and the first order follow analytically), rounds it and loses what it
// cannot reproduce, with warnings that say where; deep narrow features do not demold; a rigid
// chain wants draft; precompensation brings the copy back to the design's scale and polarity.
#include "fabrication/Replication.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

constexpr double kPi = 3.14159265358979323846;

MicroRelief grating(std::size_t period, std::size_t raised, double dx, double depth, std::size_t nx = 120, std::size_t ny = 8)
{
    MicroRelief r;
    r.nx = nx;
    r.ny = ny;
    r.dx = r.dy = dx;
    r.levels = {0.0, depth};
    r.height.resize(nx * ny);
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i)
            r.height[i + nx * j] = i % period < raised ? depth : 0.0;
    return r;
}

ReplicationChain ideal(const std::string& start = "master")
{
    ReplicationChain c;
    c.id = "ideal";
    c.name = "Ideal";
    c.start = start;
    ReplicationStep mold, cast;
    mold.kind = "mold";
    cast.kind = "cast";
    c.steps = start == "master" ? std::vector<ReplicationStep>{mold, cast} : std::vector<ReplicationStep>{cast};
    return c;
}

const ReplicationWarning* warning(const ReplicationResult& r, const std::string& id)
{
    for (const ReplicationWarning& w : r.warnings)
        if (w.id == id)
            return &w;
    return nullptr;
}

}  // namespace

TEST(Replication, AnIdealChainInvertsAndRestoresTheRelief)
{
    const MicroRelief master = grating(20, 10, 1e-6, 1e-6);
    auto r = replicate(master, ideal());
    ASSERT_TRUE(r) << r.message();
    ASSERT_EQ(r.value().stages.size(), 3u);
    EXPECT_FALSE(r.value().stages[0].inverted);
    EXPECT_TRUE(r.value().stages[1].inverted);   // the mold is the negative
    EXPECT_FALSE(r.value().stages[2].inverted);  // the cast is positive again
    EXPECT_EQ(r.value().stages[1].relief.at(0, 0), 0.0);
    EXPECT_EQ(r.value().stages[1].relief.at(15, 0), 1e-6);
    EXPECT_EQ(r.value().copy.height, master.height);
    EXPECT_EQ(r.value().classification, "replicable") << r.value().summary;
    EXPECT_DOUBLE_EQ(r.value().lateralScale, 1.0);
    EXPECT_TRUE(r.value().warnings.empty());
}

// Shrinkage: the period becomes Λ(1 − s1)(1 − s2), and the first order follows sin θ' = sin θ / L.
TEST(Replication, ShrinkageScalesThePeriodAndMovesTheOrdersAsStated)
{
    const MicroRelief master = grating(20, 10, 1e-6, 1e-6);
    const ReplicationChain* pu = findReplicationChain(replicationChains(), "pdms-polyurethane");
    ASSERT_NE(pu, nullptr);
    auto r = replicate(master, *pu, 20e-6, 633e-9);
    ASSERT_TRUE(r) << r.message();
    const double L = (1.0 - 0.01) * (1.0 - 0.005);
    EXPECT_NEAR(r.value().lateralScale, L, 1e-12);
    EXPECT_NEAR(r.value().copy.dx, 1e-6 * L, 1e-18);
    const double theta = std::asin(633e-9 / 20e-6) * 180.0 / kPi, shifted = std::asin(633e-9 / (20e-6 * L)) * 180.0 / kPi;
    char expected[64];
    std::snprintf(expected, sizeof expected, "from %.3f° to %.3f°", theta, shifted);
    bool stated = false;
    for (const std::string& s : r.value().statements)
        stated = stated || s.find(expected) != std::string::npos;
    EXPECT_TRUE(stated) << expected;
    // The depth shrinks too: the copy's depth is the master's times the depth scale.
    const auto [lo, hi] = std::minmax_element(r.value().copy.height.begin(), r.value().copy.height.end());
    EXPECT_NEAR(*hi - *lo, 1e-6 * r.value().depthScale, 1e-12);
    // UV resin shrinks more in depth than across.
    auto uv = replicate(master, *findReplicationChain(replicationChains(), "pdms-uv-resin"));
    ASSERT_TRUE(uv);
    EXPECT_LT(uv.value().depthScale, uv.value().lateralScale);
}

// Rounding and lost detail: a step that reproduces 2 µm loses 1 µm lines and says where the
// first one was; rounding over several samples softens the steps.
TEST(Replication, DetailBelowAStepsResolutionIsLostAndRoundingSoftensTheSteps)
{
    MicroRelief master = grating(20, 10, 0.5e-6, 1e-6);
    // One narrow line of 1 µm (two samples) in the first gap.
    for (std::size_t j = 0; j < master.ny; ++j)
        master.height[14 + master.nx * j] = master.height[15 + master.nx * j] = 1e-6;
    ReplicationChain c = ideal();
    c.steps[0].resolution = 2e-6;
    auto r = replicate(master, c);
    ASSERT_TRUE(r) << r.message();
    const ReplicationWarning* lost = warning(r.value(), "resolution");
    ASSERT_NE(lost, nullptr);
    EXPECT_TRUE(lost->located);
    EXPECT_NEAR(lost->x, master.x(14) + 0.5 * master.dx, 1e-12);
    EXPECT_EQ(r.value().copy.at(14, 0), 0.0);  // the line is gone
    EXPECT_EQ(r.value().copy.at(5, 0), 1e-6);  // the 5 µm lines stay
    EXPECT_EQ(r.value().classification, "replicable-with-warnings");

    c = ideal();
    c.steps[1].roundingRadius = 1e-6;  // four samples
    r = replicate(grating(20, 10, 0.5e-6, 1e-6), c);
    ASSERT_TRUE(r);
    const MicroRelief& copy = r.value().copy;
    EXPECT_TRUE(copy.levels.empty());
    EXPECT_GT(copy.at(10, 4), 0.0);  // the foot of the step is filled
    EXPECT_LT(copy.at(9, 4), 1e-6);  // its top corner is rounded off
    EXPECT_NEAR(copy.at(5, 4), 1e-6, 1e-12);  // the middle of a line is untouched

    // Rounding finer than the sampling is not modelled, and says so.
    c = ideal();
    c.steps[1].roundingRadius = 0.1e-6;
    r = replicate(grating(20, 10, 1e-6, 1e-6), c);
    ASSERT_TRUE(r);
    EXPECT_NE(warning(r.value(), "rounding-unresolved"), nullptr);
}

// Demolding: grooves deeper than twice their width do not come out of a silicone mold intact; a
// rigid chain wants draft on vertical walls.
TEST(Replication, DeepNarrowFeaturesDoNotDemoldAndRigidChainsWantDraft)
{
    const ReplicationChain* pu = findReplicationChain(replicationChains(), "pdms-polyurethane");
    auto deep = replicate(grating(20, 10, 1e-6, 25e-6), *pu);  // 10 µm wide, 25 µm deep: 2.5:1
    ASSERT_TRUE(deep);
    const ReplicationWarning* a = warning(deep.value(), "aspect-ratio");
    ASSERT_NE(a, nullptr);
    EXPECT_TRUE(a->located);
    EXPECT_GT(a->count, 0u);
    EXPECT_NE(a->message.find("2.5:1"), std::string::npos) << a->message;
    EXPECT_EQ(deep.value().classification, "not-replicable");

    auto shallow = replicate(grating(20, 10, 1e-6, 5e-6), *pu);
    ASSERT_TRUE(shallow);
    EXPECT_EQ(warning(shallow.value(), "aspect-ratio"), nullptr);
    EXPECT_NE(shallow.value().classification, "not-replicable");

    const ReplicationChain* epoxy = findReplicationChain(replicationChains(), "epoxy-epoxy");
    auto rigid = replicate(grating(20, 10, 1e-6, 5e-6), *epoxy);
    ASSERT_TRUE(rigid);
    const ReplicationWarning* d = warning(rigid.value(), "draft");
    ASSERT_NE(d, nullptr);
    EXPECT_TRUE(d->located);
    EXPECT_NE(d->message.find("3.0° of draft"), std::string::npos) << d->message;
    EXPECT_EQ(rigid.value().classification, "replicable-with-warnings");

    // A gentle continuous relief (walls well under 87°) needs no warning about draft.
    MicroRelief wave = grating(20, 10, 1e-6, 1e-6);
    wave.levels.clear();
    for (std::size_t j = 0; j < wave.ny; ++j)
        for (std::size_t i = 0; i < wave.nx; ++i)
            wave.height[i + wave.nx * j] = 0.5e-6 * (1.0 + std::sin(2.0 * kPi * static_cast<double>(i) / 20.0));
    auto smooth = replicate(wave, *epoxy);
    ASSERT_TRUE(smooth);
    EXPECT_EQ(warning(smooth.value(), "draft"), nullptr);
}

// Precompensation: the part made larger and deeper (and inverted for a negative mold), so that
// the chain's copy has the design's scale and polarity.
TEST(Replication, PrecompensationBringsTheCopyBackToTheDesign)
{
    const MicroRelief design = grating(20, 10, 1e-6, 1e-6);
    for (const char* id : {"pdms-polyurethane", "negative-mold-silicone"}) {
        const ReplicationChain& c = *findReplicationChain(replicationChains(), id);
        auto part = precompensate(design, c);
        ASSERT_TRUE(part) << part.message();
        EXPECT_GT(part.value().part.dx, design.dx) << id;
        if (c.start == "negative-mold")
            EXPECT_EQ(part.value().part.at(5, 0), 0.0) << id;  // inverted: the lines are grooves in the mold
        auto copy = replicate(part.value().part, c);
        ASSERT_TRUE(copy) << copy.message();
        EXPECT_NEAR(copy.value().copy.dx, design.dx, 1e-15) << id;
        const auto [lo, hi] = std::minmax_element(copy.value().copy.height.begin(), copy.value().copy.height.end());
        EXPECT_NEAR(*hi - *lo, 1e-6, 1e-12) << id;
        // The copy has the design's polarity: high where the design is high.
        EXPECT_GT(copy.value().copy.at(5, 4), copy.value().copy.at(15, 4)) << id;
    }
}

TEST(Replication, ChainsAreValidatedAndRoundTrip)
{
    EXPECT_EQ(replicationChains().size(), 4u);
    for (const ReplicationChain& c : replicationChains()) {
        EXPECT_TRUE(validateReplicationChain(c)) << c.id;
        auto back = replicationChainFromJson(c.toJson());
        ASSERT_TRUE(back) << c.id << ": " << back.message();
        EXPECT_EQ(back.value().toJson(), c.toJson());
        bool said = false;
        for (const std::string& l : c.limitations)
            said = said || l.find("does not reproduce every diffractive structure") != std::string::npos;
        EXPECT_TRUE(said) << c.id;
    }
    ReplicationChain c = ideal();
    c.steps.pop_back();  // ends in a mold
    EXPECT_FALSE(validateReplicationChain(c));
    c = ideal();
    std::swap(c.steps[0], c.steps[1]);  // a cast straight from a master
    EXPECT_FALSE(validateReplicationChain(c));
    c = ideal();
    c.steps[0].shrinkage = 0.6;
    EXPECT_FALSE(validateReplicationChain(c));
    c = ideal("negative-mold");
    EXPECT_TRUE(validateReplicationChain(c));
    c.start = "a drawing";
    EXPECT_FALSE(validateReplicationChain(c));
}
