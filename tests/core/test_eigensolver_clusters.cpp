// Degenerate clusters in the iterative eigensolver (REQ-CHAT-20261130-021): every member of a
// degenerate cluster within the requested count is returned - the rigid-body modes of a free body,
// both members of each pair of an axisymmetric body. References: the dense solver on the same
// problem (an independent method), the six rigid modes a free body has, the pairs symmetry implies.

#include "coupling/HandBell.h"
#include "HandBellFixture.h"
#include "mechanics/Analyses.h"
#include "mechanics/Eigensolver.h"
#include "mechanics/LayeredSolid.h"
#include "mechanics/Meshing.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <string>

using namespace resonant;
using namespace resonant::mechanics;

namespace {

const double kPi = std::numbers::pi;

ElasticMaterial bronze()
{
    ElasticMaterial m;
    m.name = "bronze (test)";
    m.density = 8800.0;
    m.youngsModulus = 1.05e11;
    m.poissonsRatio = 0.34;
    return m;
}

LayeredBody revolved(std::vector<std::array<double, 2>> profile, double wall, int along, int around)
{
    LayeredBody body;
    body.name = "revolved shell (test)";
    body.surface.kind = ReferenceSurface::Kind::Revolution;
    body.surface.profile = std::move(profile);
    body.surface.sweep = 2 * kPi;
    body.elementsU = along;
    body.elementsV = around;
    BodyLayer layer;
    layer.name = "wall";
    layer.material.base = bronze();
    layer.thickness.start = wall;
    body.layers = {layer};
    return body;
}

// Every value not below `floor` has a partner within the relative tolerance, except those listed as single.
int unpaired(const std::vector<double>& f, double floor, double tolerance)
{
    int count = 0;
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] < floor)
            continue;
        bool partner = false;
        for (size_t j = 0; j < f.size(); ++j)
            partner = partner || (j != i && std::abs(f[j] - f[i]) <= tolerance * f[i]);
        count += !partner;
    }
    return count;
}

}  // namespace

TEST(EigensolverClusters, TheIterativeSolverAgreesWithTheDenseOneOnADegenerateProblem)
{
    // A simply supported square plate: its (m, n) and (n, m) modes are degenerate.
    StructuralModel plate = rectangularGrid(ElementKind::Plate, Vec3::Zero(), Vec3::UnitX(), Vec3::UnitY(), 0.3, 0.3, 14, 14, 1e-3, 0.0, bronze());
    for (size_t node = 0; node < plate.nodes.size(); ++node) {
        const Vec3& x = plate.nodes[node];
        if (std::abs(std::abs(x.x()) - 0.15) < 1e-9 || std::abs(std::abs(x.y()) - 0.15) < 1e-9)
            plate.fix(node, 0);
    }
    const SystemMatrices s = assemble(plate);
    ASSERT_LE(s.map.freeCount(), kDenseEigenLimit);
    auto dense = lowestEigenpairs(s.stiffness, s.mass, 14, -1.0);
    auto iterative = lowestEigenpairs(s.stiffness, s.mass, 14, -1.0, 1e-8, nullptr, true);
    ASSERT_TRUE(dense && iterative) << dense.message() << iterative.message();
    ASSERT_EQ(iterative.value().values.size(), 14);
    for (int i = 0; i < 14; ++i)
        EXPECT_NEAR(iterative.value().values(i), dense.value().values(i), 1e-8 * dense.value().values(i)) << "mode " << i;
    for (double r : iterative.value().residuals)
        EXPECT_LT(r, 1e-8);
    // Pairs from the first run and from the deflated restarts form one M-orthonormal set.
    const Eigen::MatrixXd& v = iterative.value().vectors;
    const Eigen::MatrixXd gram = v.transpose() * (s.mass * v);
    EXPECT_LT((gram - Eigen::MatrixXd::Identity(14, 14)).cwiseAbs().maxCoeff(), 1e-8);
    EXPECT_NE(iterative.value().method.find("deflated restart"), std::string::npos) << iterative.value().method;
    EXPECT_EQ(iterative.value().method.find("may be incomplete"), std::string::npos) << iterative.value().method;
}

TEST(EigensolverClusters, AFreeHemisphereHasAllSixRigidModes)
{
    std::vector<std::array<double, 2>> quarter;
    for (int i = 0; i <= 12; ++i) {
        const double t = kPi / 2 * i / 12;
        quarter.push_back({0.1 * std::sin(t), 0.1 * (1 - std::cos(t))});
    }
    auto modes = solveLayeredModal(revolved(quarter, 0.003, 12, 64), LayeredSupports{}, 12);
    ASSERT_TRUE(modes) << modes.message();
    const std::vector<double>& f = modes.value().frequencies;
    int rigid = 0;
    for (double x : f)
        rigid += x < 1.0;
    EXPECT_EQ(rigid, 6);
    EXPECT_NEAR(f[6], f[7], 1e-6 * f[7]);  // the (2, 0) pair
}

TEST(EigensolverClusters, AFreeOpenCylinderReturnsBothMembersOfEveryPair)
{
    auto modes = solveLayeredModal(revolved({{0.1, 0.0}, {0.1, 0.05}, {0.1, 0.1}}, 0.002, 12, 96), LayeredSupports{}, 18);
    ASSERT_TRUE(modes) << modes.message();
    const std::vector<double>& f = modes.value().frequencies;
    int rigid = 0;
    for (double x : f)
        rigid += x < 1.0;
    EXPECT_EQ(rigid, 6);
    // The lowest twelve elastic modes of the free cylinder are the n = 2..7 pairs (m = 0 and m = 1): all paired.
    EXPECT_EQ(unpaired(f, 1.0, 1e-6), 0);
}

// On the hand bell's first, coarse mesh (24 around): the solver's pairing does not depend on the mesh, and the
// converged reference mesh's pairs are checked by HandBellMesh.TheReferenceMeshIsWithinHalfAPercentOfAFinerOne
// (REQ-CHAT-20261130-020; its 24 modes take tens of seconds).
TEST(EigensolverClusters, TheHandBellsModesComeInPairs)
{
    auto modes = coupling::handBellModes(hand_bell_test::coarseBell(), 12);
    ASSERT_TRUE(modes) << modes.message();
    for (const auto& m : modes.value().modes) {
        if (m.nodalDiameters > 0) {
            EXPECT_GE(m.partner, 0) << m.frequency << " Hz, n = " << m.nodalDiameters;
        }
    }
}
