// Waves guided along a line defect (RES-META-024, Prompt 31 section 5.5): a row of rods removed from a
// sonic crystal with a complete gap. Its guided bands lie inside the gap, sit in the channel and decay into
// the cladding; the truncation is shown converged; adjacent guides couple through the cladding, and the
// coupling falls by a constant factor for every two rows added (the evanescent decay across the gap).
#include "acoustics/Waveguides.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

StructureMaterials materials()
{
    StructureMaterials m;
    for (const auto& [id, density, speed] : {std::tuple{"air", 1.2, 343.0}, std::tuple{"dense", 2000.0, 700.0}}) {
        StructureMaterial s;
        s.id = s.name = id;
        s.density = density;
        s.soundSpeed = speed;
        m.byId.emplace(s.id, s);
    }
    return m;
}

// Rods of radius 0.4 a (a = 20 mm) in air: a complete gap from 8.6 to 11.0 kHz.
UnitCell host()
{
    return circularInclusionCell(Lattice::square(0.02), 0.008, "air", "dense");
}

const GuidedMode* evenMode(const GuideAnalysis& g)
{
    const GuidedMode* best = nullptr;
    for (const GuidedMode& m : g.modes)
        if (m.parity > 0.9 && (!best || m.wavevector.size() > best->wavevector.size()))
            best = &m;
    return best;
}

}  // namespace

TEST(Waveguides, ALineDefectGuidesInsideTheGapAndAdjacentGuidesCoupleLessThroughMoreCladding)
{
    GuideOptions options;
    options.harmonics = 4;
    options.points = 5;
    std::vector<double> splitting, decay;
    for (int rows : {3, 5, 7}) {
        options.rows = rows;
        options.convergence = rows == 7;
        const auto g = guidedModes(host(), materials(), options);
        ASSERT_TRUE(g) << g.message();
        EXPECT_NEAR(g.value().hostGap.lowerEdge, 8600.0, 50.0);
        EXPECT_NEAR(g.value().hostGap.upperEdge, 11049.0, 50.0);
        const GuidedMode* even = evenMode(g.value());
        ASSERT_NE(even, nullptr) << rows;
        for (double f : even->frequency) {
            EXPECT_GT(f, g.value().gapLowerHz);
            EXPECT_LT(f, g.value().gapUpperHz);
        }
        // The splitting at k = 3 pi / (4 a), where the even band lies in the gap for every supercell.
        const auto at = std::find_if(even->wavevector.begin(), even->wavevector.end(), [](double k) { return std::abs(k - 117.8) < 0.1; });
        ASSERT_NE(at, even->wavevector.end()) << rows;
        splitting.push_back(even->splitting[static_cast<size_t>(at - even->wavevector.begin())]);
        decay.push_back(even->claddingDecay);
        if (rows == 7) {
            // Guided: concentrated in the channel (a seventh of the area) and decaying into the cladding.
            EXPECT_GT(even->channelShare, 2.0 * even->channelArea);
            EXPECT_LT(even->claddingDecay, 0.1);  // 0.04 measured
            // Dispersive (9.2 to 10.6 kHz across the zone) and slower than sound in air.
            EXPECT_GT(even->highestHz - even->lowestHz, 1000.0);
            for (double v : even->groupVelocity)
                EXPECT_LT(std::abs(v), 343.0);
            // 4 against 3 harmonics along the channel (and 28 against 21 across): 2e-4 measured.
            EXPECT_GE(g.value().convergence, 0.0);
            EXPECT_LT(g.value().convergence, 1e-3);
            EXPECT_FALSE(g.value().toJson()["modes"].empty());
        }
    }
    // Coupling through 2, 4 and 6 rows of cladding: 527, 119 and 26 Hz measured, a factor of about 4.5 for
    // every two rows, the mark of an evanescent field across the gap. The field half way to the next guide
    // falls alike.
    EXPECT_GT(splitting[0] / splitting[1], 3.0);
    EXPECT_GT(splitting[1] / splitting[2], 3.0);
    EXPECT_NEAR((splitting[0] / splitting[1]) / (splitting[1] / splitting[2]), 1.0, 0.2);
    EXPECT_GT(decay[0], decay[1]);
    EXPECT_GT(decay[1], decay[2]);
}

TEST(Waveguides, WhatDoesNotGuideOrCannotBeModelledIsRefused)
{
    // Thin rods: no complete gap, so a channel cannot hold a wave.
    EXPECT_FALSE(guidedModes(circularInclusionCell(Lattice::square(0.02), 0.003, "air", "dense"), materials()));
    EXPECT_FALSE(lineDefectSupercell(circularInclusionCell(Lattice::triangular(0.02), 0.006, "air", "dense"), 5, {2}));
    EXPECT_FALSE(lineDefectSupercell(host(), 5, {7}));
    EXPECT_FALSE(lineDefectSupercell(host(), 5, {}));
    EXPECT_FALSE(lineDefectSupercell(host(), 2, {1}));
    EXPECT_FALSE(lineDefectSupercell(layeredCell(0.01, 0.01, "air", "dense"), 5, {2}));
    const auto cell = lineDefectSupercell(host(), 5, {2});
    ASSERT_TRUE(cell) << cell.message();
    EXPECT_EQ(cell.value().regions.size(), 4u);
    EXPECT_NEAR(cell.value().lattice.vectors[1].norm(), 0.1, 1e-12);
}
