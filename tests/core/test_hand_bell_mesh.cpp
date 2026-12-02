// The hand bell's reference mesh is converged (REQ-CHAT-20261130-020, RES-BELL-024): against one mesh
// refined both around the circumference and along the graded meridian, every mode the documents and the
// demonstration quote - the rocking pair (1, 0), the prime (2, 0), the torsional and the axial mode, the
// (3, 0) pair - lies within 0.5 %, and every degenerate pair is complete. Two solves, the asserted modes only.
//
// The reference (48 around, 20 along graded at 0.85 towards the crown, 2 through the wall) against
// 60 around by 26 along: about 0.15 % at most. The old reference (24 around, 10 uniform along,
// 1 through) put the prime 2.7 % and the (3, 0) pair 3.6 % above a 64-around mesh.
#include "coupling/HandBell.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <tuple>

using namespace resonant;
using namespace resonant::coupling;

namespace {

// The lowest mode of each (kind, n, m), and whether every n > 0 mode has its partner.
std::map<std::tuple<std::string, int, int>, double> lowest(const HandBellModes& m, bool& paired)
{
    std::map<std::tuple<std::string, int, int>, double> out;
    paired = true;
    for (const auto& x : m.modes) {
        if (x.nodalDiameters > 0 && x.partner < 0)
            paired = false;
        const auto key = std::make_tuple(x.kind, x.nodalDiameters, x.nodalCircles);
        if (!out.count(key))
            out[key] = x.frequency;
    }
    return out;
}

}  // namespace

TEST(HandBellMesh, TheReferenceMeshIsWithinHalfAPercentOfAFinerOne)
{
    const HandBell shipped = HandBell::reference();
    EXPECT_EQ(shipped.elementsAround, 48);
    EXPECT_EQ(shipped.elementsThrough, 2);
    HandBell finer = shipped;
    finer.elementsAround = 60;
    finer.elementsAlong = 26;
    auto a = handBellModes(shipped, 8), b = handBellModes(finer, 8);
    ASSERT_TRUE(a.ok()) << a.message();
    ASSERT_TRUE(b.ok()) << b.message();
    bool pa = false, pb = false;
    const auto fa = lowest(a.value(), pa), fb = lowest(b.value(), pb);
    EXPECT_TRUE(pa && pb) << "a degenerate pair lost a member";
    using Key = std::tuple<std::string, int, int>;
    for (const Key& key : {Key{"bending", 1, 0}, Key{"bending", 2, 0}, Key{"torsional", 0, 0}, Key{"axial", 0, 0}, Key{"bending", 3, 0}}) {
        ASSERT_TRUE(fa.count(key) && fb.count(key)) << std::get<0>(key) << " n=" << std::get<1>(key) << " is not among the lowest eight modes";
        EXPECT_NEAR(fa.at(key) / fb.at(key), 1.0, 0.005) << std::get<0>(key) << " n=" << std::get<1>(key) << ": " << fa.at(key) << " Hz against " << fb.at(key);
    }
}
