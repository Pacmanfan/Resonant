// Anisotropy of material tensors (REQ-CHAT-20261128-098, RES-FAM-040, -041): principal
// directions, rotation, the symmetry class of a stiffness in its basis, and the reasons a
// tensor is refused.
#include "materials/MaterialField.h"
#include "materials/TensorAnalysis.h"

#include <gtest/gtest.h>

#include <Eigen/Geometry>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::materials;

namespace {

using M6 = Eigen::Matrix<double, 6, 6>;

// Voigt order xx yy zz xy yz zx, engineering shear.
M6 orthotropic(double c11, double c22, double c33, double c12, double c13, double c23, double c44xy, double c55yz, double c66zx)
{
    M6 c = M6::Zero();
    c(0, 0) = c11;
    c(1, 1) = c22;
    c(2, 2) = c33;
    c(0, 1) = c(1, 0) = c12;
    c(0, 2) = c(2, 0) = c13;
    c(1, 2) = c(2, 1) = c23;
    c(3, 3) = c44xy;
    c(4, 4) = c55yz;
    c(5, 5) = c66zx;
    return c;
}

M6 isotropic(double E, double nu)
{
    const double lambda = E * nu / ((1 + nu) * (1 - 2 * nu)), mu = E / (2 * (1 + nu));
    return orthotropic(lambda + 2 * mu, lambda + 2 * mu, lambda + 2 * mu, lambda, lambda, lambda, mu, mu, mu);
}

Eigen::Matrix3d about(const Eigen::Vector3d& axis, double angle)
{
    return Eigen::AngleAxisd(angle, axis.normalized()).toRotationMatrix();
}

}  // namespace

TEST(TensorAnalysis, PrincipalDirectionsFollowTheRotationOfTheTensor)
{
    const Eigen::Matrix3d q = about({1.0, 2.0, 3.0}, 0.8);
    const Eigen::Matrix3d local = Eigen::Vector3d(1.0, 2.0, 5.0).asDiagonal();
    const Eigen::Matrix3d turned = rotateSymmetric(local, q);
    auto p = principalDirections(turned);
    ASSERT_TRUE(p) << p.message();
    EXPECT_NEAR(p.value().values[0], 1.0, 1e-12);
    EXPECT_NEAR(p.value().values[1], 2.0, 1e-12);
    EXPECT_NEAR(p.value().values[2], 5.0, 1e-12);
    for (int k = 0; k < 3; ++k)
        EXPECT_NEAR(std::abs(p.value().directions.col(k).dot(q.col(k))), 1.0, 1e-12) << k;  // up to the sign
    EXPECT_NEAR(p.value().directions.determinant(), 1.0, 1e-12);
    EXPECT_EQ(p.value().symmetry, "orthotropic");

    // Two equal values: transversely isotropic about the third; three: isotropic.
    auto uniaxial = principalDirections(rotateSymmetric(Eigen::Vector3d(2.0, 2.0, 7.0).asDiagonal(), q));
    ASSERT_TRUE(uniaxial);
    EXPECT_EQ(uniaxial.value().symmetry, "transversely-isotropic");
    EXPECT_NEAR(std::abs(uniaxial.value().directions.col(uniaxial.value().axis).dot(q.col(2))), 1.0, 1e-9);
    EXPECT_EQ(principalDirections(Eigen::Matrix3d::Identity() * 3.0).value().symmetry, "isotropic");
    // A tensor that is not symmetric has none.
    Eigen::Matrix3d skewed = local;
    skewed(0, 1) = 0.4;
    EXPECT_FALSE(principalDirections(skewed));
}

TEST(TensorAnalysis, TheSymmetryClassOfAStiffnessInItsBasis)
{
    // Isotropic: two constants, the same after any rotation.
    const M6 iso = isotropic(70e9, 0.33);
    EXPECT_EQ(classifyStiffness(iso).symmetry, "isotropic");
    EXPECT_EQ(classifyStiffness(iso).independent, 2);
    EXPECT_LT((rotateStiffness(iso, about({1.0, -2.0, 0.5}, 1.1)) - iso).norm(), 1e-6 * iso.norm());

    // Cubic (copper-like constants): three constants, an anisotropy ratio that is not one.
    const M6 cubic = orthotropic(168e9, 168e9, 168e9, 121e9, 121e9, 121e9, 75e9, 75e9, 75e9);
    EXPECT_EQ(classifyStiffness(cubic).symmetry, "cubic");
    EXPECT_EQ(classifyStiffness(rotateStiffness(cubic, about({0.0, 0.0, 1.0}, std::numbers::pi / 2))).symmetry, "cubic");

    // Transversely isotropic about z: C11 = C22, C13 = C23, C55 = C66, C44(xy) = (C11 - C12) / 2.
    const M6 hex = orthotropic(160e9, 160e9, 180e9, 90e9, 65e9, 65e9, 35e9, 47e9, 47e9);
    const auto th = classifyStiffness(hex);
    EXPECT_EQ(th.symmetry, "transversely-isotropic");
    EXPECT_EQ(th.axis, 2);
    EXPECT_EQ(th.independent, 5);
    // Tetragonal: the in-plane shear modulus is independent of C11 - C12.
    const auto tt = classifyStiffness(orthotropic(160e9, 160e9, 180e9, 90e9, 65e9, 65e9, 50e9, 47e9, 47e9));
    EXPECT_EQ(tt.symmetry, "tetragonal");
    EXPECT_EQ(tt.axis, 2);
    // Orthotropic: nine constants, three mirror planes.
    const M6 ortho = orthotropic(140e9, 12e9, 10e9, 4e9, 3.5e9, 5e9, 5e9, 3.2e9, 4.4e9);
    EXPECT_EQ(classifyStiffness(ortho).symmetry, "orthotropic");
    EXPECT_EQ(classifyStiffness(ortho).independent, 9);

    // The same orthotropic material turned 30 degrees about z keeps only the mirror normal
    // to z in this basis: it is reported monoclinic there, and the note says why.
    const auto turned = classifyStiffness(rotateStiffness(ortho, about({0.0, 0.0, 1.0}, std::numbers::pi / 6)));
    EXPECT_EQ(turned.symmetry, "monoclinic");
    EXPECT_EQ(turned.axis, 2);
    EXPECT_NE(turned.note.find("not searched"), std::string::npos);
    // Turned about a general axis it shows no symmetry element along the basis.
    EXPECT_EQ(classifyStiffness(rotateStiffness(ortho, about({1.0, 2.0, 3.0}, 0.7))).symmetry, "triclinic");
    // Turning forth and back gives the tensor again (the Bond transformation is a rotation).
    const Eigen::Matrix3d q = about({1.0, 2.0, 3.0}, 0.7);
    EXPECT_LT((rotateStiffness(rotateStiffness(ortho, q), q.transpose()) - ortho).norm(), 1e-9 * ortho.norm());
}

TEST(TensorAnalysis, AnInvalidTensorIsRefusedWithTheNumericalFindingAndItsPhysicalMeaning)
{
    // A conductivity with a negative principal value along a known direction.
    const Eigen::Matrix3d q = about({0.0, 0.0, 1.0}, 0.5);
    const Eigen::Matrix3d k = rotateSymmetric(Eigen::Vector3d(-3.0, 20.0, 20.0).asDiagonal(), q);
    const TensorCheck negative = checkSymmetricTensor(k, "thermal conductivity");
    ASSERT_FALSE(negative.valid);
    EXPECT_NE(negative.numerical.find("-3"), std::string::npos);
    EXPECT_NE(negative.physical.find("not positive definite"), std::string::npos);
    // Not symmetric.
    Eigen::Matrix3d skewed = Eigen::Matrix3d::Identity() * 10.0;
    skewed(0, 1) = 2.0;
    const TensorCheck asymmetric = checkSymmetricTensor(skewed, "permittivity");
    ASSERT_FALSE(asymmetric.valid);
    EXPECT_NE(asymmetric.numerical.find("not symmetric"), std::string::npos);
    EXPECT_TRUE(checkSymmetricTensor(Eigen::Matrix3d::Identity() * 10.0, "permittivity").valid);

    // An isotropic stiffness with a Poisson's ratio of 0.6: the bulk modulus is negative, and
    // the offending strain mode is the volumetric one.
    const TensorCheck unstable = checkStiffness(isotropic(70e9, 0.6));
    ASSERT_FALSE(unstable.valid);
    EXPECT_NE(unstable.numerical.find("0.5774, 0.5774, 0.5774"), std::string::npos) << unstable.numerical;
    EXPECT_NE(unstable.physical.find("not positive definite"), std::string::npos);
    EXPECT_TRUE(checkStiffness(isotropic(70e9, 0.33)).valid);
    // Without the major symmetry there is no strain energy.
    M6 lopsided = isotropic(70e9, 0.3);
    lopsided(0, 1) *= 1.2;
    const TensorCheck nonconservative = checkStiffness(lopsided);
    ASSERT_FALSE(nonconservative.valid);
    EXPECT_NE(nonconservative.physical.find("strain-energy"), std::string::npos);

    // In-plane constants: |nu12| below sqrt(E1 / E2).
    EXPECT_TRUE(checkInPlaneConstants(140e9, 10e9, 5e9, 0.3).valid);
    EXPECT_FALSE(checkInPlaneConstants(10e9, 40e9, 4e9, 0.6).valid);   // sqrt(0.25) = 0.5
    EXPECT_TRUE(checkInPlaneConstants(10e9, 40e9, 4e9, 0.45).valid);
    EXPECT_FALSE(checkInPlaneConstants(10e9, 40e9, -4e9, 0.2).valid);
}
