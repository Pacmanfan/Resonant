// Elastic homogenization of a periodic voxel cell (REQ-CHAT-20261128-101, RES-MECH-024):
// against the exact effective stiffness of a laminate (the Backus average), the Voigt and
// Reuss bounds, the symmetry a cell's geometry imposes, the lattice families' own relations,
// and the closed forms of plane waves and engineering constants.
#include "materials/TensorAnalysis.h"
#include "matter/Families.h"
#include "mechanics/ElasticHomogenization.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::mechanics;

namespace {

ElasticCell layered(int axis, int layers, int stiffLayers, const Stiffness6& stiff, const Stiffness6& soft)
{
    ElasticCell cell;
    cell.n = {2, 2, 2};
    cell.n[static_cast<size_t>(axis)] = layers;
    cell.size = {1e-3, 1e-3, 1e-3};
    cell.materials = {soft, stiff};
    for (int k = 0; k < cell.n[2]; ++k)
        for (int j = 0; j < cell.n[1]; ++j)
            for (int i = 0; i < cell.n[0]; ++i) {
                const int along = axis == 0 ? i : axis == 1 ? j : k;
                cell.material.push_back(along < stiffLayers ? 1 : 0);
            }
    return cell;
}

double energy(const Stiffness6& c, const Eigen::Matrix<double, 6, 1>& e)
{
    return e.dot(c * e);
}

}  // namespace

TEST(ElasticHomogenization, AHomogeneousCellAndWhatIsRefused)
{
    const Stiffness6 c = isotropicStiffness(70e9, 0.33);
    ElasticCell cell = layered(2, 4, 2, c, c);
    auto r = homogenizeElastic(cell);
    ASSERT_TRUE(r) << r.message();
    EXPECT_LT((r.value().effective - c).norm(), 1e-8 * c.norm());
    // Refused: a stiffness of zero (an empty phase needs a small one), a missing voxel, an index out of range.
    ElasticCell bad = cell;
    bad.materials[0] = Stiffness6::Zero();
    ASSERT_FALSE(homogenizeElastic(bad));
    EXPECT_NE(homogenizeElastic(bad).message().find("small stiffness"), std::string::npos);
    bad = cell;
    bad.material.pop_back();
    EXPECT_FALSE(homogenizeElastic(bad));
    bad = cell;
    bad.material[0] = 7;
    EXPECT_FALSE(homogenizeElastic(bad));
}

TEST(ElasticHomogenization, ALaminateMatchesTheExactBackusAverage)
{
    // Two isotropic materials in layers normal to z, a quarter of the stiff one. The exact
    // effective stiffness of a laminate (Backus 1962), with <.> the thickness average:
    //   C33 = <1 / c33>^-1                     C13 = <c13 / c33> / <1 / c33>
    //   C11 = <c11 - c13^2 / c33> + <c13 / c33>^2 / <1 / c33>
    //   C12 = <c12 - c13^2 / c33> + <c13 / c33>^2 / <1 / c33>
    //   C_yz = C_zx = <1 / mu>^-1              C_xy = <mu>
    const double E1 = 70e9, nu1 = 0.33, E2 = 3e9, nu2 = 0.40, f1 = 0.25, f2 = 0.75;
    auto lame = [](double E, double nu, double& lambda, double& mu) {
        lambda = E * nu / ((1 + nu) * (1 - 2 * nu));
        mu = E / (2 * (1 + nu));
    };
    double l1, m1, l2, m2;
    lame(E1, nu1, l1, m1);
    lame(E2, nu2, l2, m2);
    auto avg = [&](double a, double b) { return f1 * a + f2 * b; };
    const double c33a = l1 + 2 * m1, c33b = l2 + 2 * m2;
    const double inv33 = avg(1 / c33a, 1 / c33b), r13 = avg(l1 / c33a, l2 / c33b);
    const double C33 = 1 / inv33, C13 = r13 / inv33;
    const double C11 = avg(c33a - l1 * l1 / c33a, c33b - l2 * l2 / c33b) + r13 * r13 / inv33;
    const double C12 = avg(l1 - l1 * l1 / c33a, l2 - l2 * l2 / c33b) + r13 * r13 / inv33;
    const double Cshear = 1 / avg(1 / m1, 1 / m2), Cxy = avg(m1, m2);

    const ElasticCell cell = layered(2, 8, 2, isotropicStiffness(E1, nu1), isotropicStiffness(E2, nu2));
    auto r = homogenizeElastic(cell, 1e-11);
    ASSERT_TRUE(r) << r.message();
    const Stiffness6& c = r.value().effective;
    const double tol = 1e-6 * C11;
    EXPECT_NEAR(c(0, 0), C11, tol);
    EXPECT_NEAR(c(1, 1), C11, tol);
    EXPECT_NEAR(c(2, 2), C33, tol);
    EXPECT_NEAR(c(0, 1), C12, tol);
    EXPECT_NEAR(c(0, 2), C13, tol);
    EXPECT_NEAR(c(1, 2), C13, tol);
    EXPECT_NEAR(c(3, 3), Cxy, tol);     // xy: the layers shear in parallel
    EXPECT_NEAR(c(4, 4), Cshear, tol);  // yz: in series
    EXPECT_NEAR(c(5, 5), Cshear, tol);  // zx: in series
    EXPECT_LT(r.value().hillMandel, 1e-8);
    EXPECT_LT(r.value().asymmetry, 1e-8);
    // The laminate is transversely isotropic about its normal, with five constants.
    const auto symmetry = materials::classifyStiffness(c, 1e-6);
    EXPECT_EQ(symmetry.symmetry, "transversely-isotropic");
    EXPECT_EQ(symmetry.axis, 2);

    // Layers normal to x instead: the same numbers with the axes exchanged.
    auto turned = homogenizeElastic(layered(0, 8, 2, isotropicStiffness(E1, nu1), isotropicStiffness(E2, nu2)), 1e-11);
    ASSERT_TRUE(turned) << turned.message();
    EXPECT_NEAR(turned.value().effective(0, 0), C33, tol);
    EXPECT_NEAR(turned.value().effective(2, 2), C11, tol);
    EXPECT_NEAR(turned.value().effective(4, 4), Cxy, tol);     // yz: now in the plane of the layers
    EXPECT_NEAR(turned.value().effective(3, 3), Cshear, tol);  // xy: across them
}

TEST(ElasticHomogenization, AnInclusionLiesBetweenTheReussAndVoigtBoundsAndKeepsTheCellsSymmetry)
{
    // A stiff cube in the middle of a soft cubic cell (an eighth of the volume).
    ElasticCell cell;
    const int n = 8;
    cell.n = {n, n, n};
    cell.size = {1e-3, 1e-3, 1e-3};
    cell.materials = {isotropicStiffness(3e9, 0.40), isotropicStiffness(200e9, 0.30)};
    cell.density = {1200.0, 7800.0};
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i)
                cell.material.push_back(i >= 2 && i < 6 && j >= 2 && j < 6 && k >= 2 && k < 6 ? 1 : 0);
    auto r = homogenizeElastic(cell, 1e-10);
    ASSERT_TRUE(r) << r.message();
    const Stiffness6 voigt = voigtStiffness(cell), reuss = reussStiffness(cell);
    Eigen::Matrix<double, 6, 1> strains[4];
    strains[0] << 1, 0, 0, 0, 0, 0;
    strains[1] << 1, 1, 1, 0, 0, 0;
    strains[2] << 0, 0, 0, 1, 0, 0;
    strains[3] << 0.3, -0.2, 0.5, 0.4, -0.1, 0.2;
    for (const auto& e : strains) {
        EXPECT_LT(energy(r.value().effective, e), energy(voigt, e));
        EXPECT_GT(energy(r.value().effective, e), energy(reuss, e));
    }
    EXPECT_LT(r.value().hillMandel, 1e-7);
    EXPECT_LT(r.value().asymmetry, 1e-7);
    // A cubic arrangement of a cube gives a cubic tensor: three constants, not two.
    const auto symmetry = materials::classifyStiffness(r.value().effective, 1e-5);
    EXPECT_EQ(symmetry.symmetry, "cubic");
    const double anisotropy = 2.0 * r.value().effective(3, 3) / (r.value().effective(0, 0) - r.value().effective(0, 1));
    EXPECT_GT(std::abs(anisotropy - 1.0), 0.01);
    // The effective density is the volume average, exactly.
    EXPECT_NEAR(effectiveDensity(cell).value(), 0.125 * 7800.0 + 0.875 * 1200.0, 1e-9);
    cell.density.clear();
    EXPECT_FALSE(effectiveDensity(cell));
}

TEST(ElasticHomogenization, ACubicLatticeCarriesAlongItsStrutsAndTheCellsOfAFamilyDiffer)
{
    // The cubic strut lattice of the families, voxelized: 20 voxels per cell, struts of 4.
    const int n = 20;
    const double Es = 70e9;
    auto cellOf = [&](const std::string& family, const matter::FamilyParameters& p) {
        ElasticCell cell;
        cell.n = {n, n, n};
        cell.size = {1.0, 1.0, 1.0};
        cell.materials = {isotropicStiffness(1e-6 * Es, 0.3), isotropicStiffness(Es, 0.3)};
        const auto voxels = matter::voxelize({{family, p}}, n).value();
        for (auto v : voxels)
            cell.material.push_back(v);
        return cell;
    };
    const ElasticCell cubic = cellOf("cubic", {{"cellSize", 1.0}, {"strutDiameter", 0.2}});
    auto r = homogenizeElastic(cubic, 1e-8);
    ASSERT_TRUE(r) << r.message();
    auto constants = engineeringConstants(r.value().effective);
    ASSERT_TRUE(constants) << constants.message();
    // Along a cell edge the aligned strut carries the load with its own cross-section (the
    // voxels of one strut in a plane between the nodes), a little more for the nodes.
    int section = 0;
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            section += cubic.material[static_cast<size_t>(n / 2) + static_cast<size_t>(n) * (j + static_cast<size_t>(n) * k)];
    const double area = static_cast<double>(section) / (n * n);
    EXPECT_GT(constants.value().E1 / Es, area);
    EXPECT_LT(constants.value().E1 / Es, 1.25 * area);
    // The family's relation E / Es = rho / 3 is the same to first order.
    const double rho = phaseFractions(cubic)[1];
    EXPECT_NEAR(constants.value().E1 / Es, rho / 3.0, 0.35 * rho / 3.0);
    // Cubic symmetry, and strongly anisotropic: in shear the struts bend.
    EXPECT_EQ(materials::classifyStiffness(r.value().effective, 1e-4).symmetry, "cubic");
    EXPECT_LT(constants.value().G12, 0.2 * constants.value().E1);

    // A closed-cell family of about the same density is far stiffer in shear: its walls
    // carry shear in their plane. Families do not share one behaviour.
    const ElasticCell closed = cellOf("closed-cell-cubic", {{"cellSize", 1.0}, {"wallThickness", 0.05}});
    auto rc = homogenizeElastic(closed, 1e-8);
    ASSERT_TRUE(rc) << rc.message();
    auto cc = engineeringConstants(rc.value().effective);
    ASSERT_TRUE(cc);
    EXPECT_GT(cc.value().G12 / phaseFractions(closed)[1], 5.0 * constants.value().G12 / rho);
}

TEST(ElasticHomogenization, PlaneWavesAndEngineeringConstantsInClosedForm)
{
    const double E = 70e9, nu = 0.33, rho = 2700.0;
    const Stiffness6 c = isotropicStiffness(E, nu);
    const double lambda = E * nu / ((1 + nu) * (1 - 2 * nu)), mu = E / (2 * (1 + nu));
    auto waves = planeWaves(c, rho, {1.0, 2.0, -0.5});
    ASSERT_TRUE(waves) << waves.message();
    // Isotropic: two shear waves at sqrt(mu / rho) and one longitudinal at sqrt((lambda + 2 mu) / rho), in any direction.
    EXPECT_NEAR(waves.value().speed[0], std::sqrt(mu / rho), 1e-6);
    EXPECT_NEAR(waves.value().speed[1], std::sqrt(mu / rho), 1e-6);
    EXPECT_NEAR(waves.value().speed[2], std::sqrt((lambda + 2 * mu) / rho), 1e-6);
    EXPECT_NEAR(waves.value().impedance[2], rho * std::sqrt((lambda + 2 * mu) / rho), 1e-3);
    // The longitudinal wave is polarized along the direction.
    const Eigen::Vector3d n = Eigen::Vector3d(1.0, 2.0, -0.5).normalized();
    EXPECT_NEAR(std::abs(waves.value().polarization.col(2).dot(n)), 1.0, 1e-9);
    EXPECT_FALSE(planeWaves(c, 0.0, {1, 0, 0}));
    EXPECT_FALSE(planeWaves(c, rho, {0, 0, 0}));

    auto constants = engineeringConstants(c);
    ASSERT_TRUE(constants);
    EXPECT_NEAR(constants.value().E1, E, 1e-3);
    EXPECT_NEAR(constants.value().G12, mu, 1e-3);
    EXPECT_NEAR(constants.value().nu12, nu, 1e-12);
    EXPECT_FALSE(engineeringConstants(Stiffness6::Zero()));
}
