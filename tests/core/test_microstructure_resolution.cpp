// Explicit microstructure (REQ-CHAT-20261128-100, RES-MSC-018): what a voxel model resolves -
// dimensions, voxel size, the thickness of each phase in voxels, interfaces - and the local
// fields it carries, against the series fields of a laminate and the field inside a sphere.
#include "matter/Families.h"
#include "multiscale/Microstructure.h"
#include "multiscale/PotentialHomogenization.h"
#include "multiscale/Resolution.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::multiscale;
using nlohmann::json;

namespace {

VoxelRve layered(int periods)
{
    auto rve = generateRve({{"generator", "layered"}, {"voxels", {4, 4, 16}}, {"size", {1e-3, 1e-3, 1e-3}}, {"phases", {"a", "b"}},
                            {"axis", 2}, {"fractions", {0.25, 0.75}}, {"periods", periods}});
    EXPECT_TRUE(rve) << rve.message();
    return rve.value();
}

PotentialProblem problemOf(const VoxelRve& rve, const std::vector<double>& k)
{
    PotentialProblem p;
    p.n = rve.n;
    p.size = rve.size;
    p.periodic = rve.periodic;
    for (auto phase : rve.phase)
        p.K.push_back(Eigen::Matrix3d::Identity() * k[phase]);
    return p;
}

}  // namespace

TEST(MicrostructureResolution, ALayeredCellReportsItsDimensionsThicknessesAndInterfaces)
{
    const ResolutionReport r = resolutionOf(layered(1));
    EXPECT_EQ(r.voxels, (std::array<int, 3>{4, 4, 16}));
    EXPECT_NEAR(r.voxel[2], 1e-3 / 16, 1e-18);
    EXPECT_NEAR(r.voxel[0], 1e-3 / 4, 1e-18);
    ASSERT_EQ(r.phases.size(), 2u);
    // The thin layer is a quarter of the cell: 4 voxels of 62.5 um; the other 12.
    EXPECT_NEAR(r.phases[0].thickness, 0.25e-3, 1e-12);
    EXPECT_NEAR(r.phases[1].thickness, 0.75e-3, 1e-12);
    EXPECT_NEAR(r.phases[0].thicknessVoxels, 4.0, 1e-9);
    EXPECT_TRUE(r.phases[0].resolved);
    EXPECT_TRUE(r.resolved);
    EXPECT_NEAR(r.minimumFeature, 0.25e-3, 1e-12);
    // One periodic layer has two faces: 2 x (1 mm)^2 of interface.
    ASSERT_EQ(r.interfaces.size(), 1u);
    EXPECT_NEAR(r.interfaces[0].area, 2e-6, 1e-15);
    EXPECT_FALSE(r.limitations.empty());

    // Two periods: the thin layers are 2 voxels each. With 4 required they are not resolved,
    // and the report says so; it does not call the model resolved.
    const ResolutionReport fine = resolutionOf(layered(2));
    EXPECT_NEAR(fine.phases[0].thicknessVoxels, 2.0, 1e-9);
    EXPECT_FALSE(fine.phases[0].resolved);
    EXPECT_NEAR(fine.phases[0].underResolved, 1.0, 1e-12);
    EXPECT_TRUE(fine.phases[1].resolved);
    EXPECT_FALSE(fine.resolved);
    bool said = false;
    for (const auto& l : fine.limitations)
        said = said || l.find("not resolved") != std::string::npos;
    EXPECT_TRUE(said);
    // The requirement is a stated number: with 2 it holds, with 6 neither period does.
    EXPECT_TRUE(resolutionOf(layered(2), 2).resolved);
    EXPECT_FALSE(resolutionOf(layered(1), 6).resolved);
    EXPECT_TRUE(resolves(0.25e-3, 1e-3 / 16));
    EXPECT_FALSE(resolves(0.2e-3, 1e-3 / 16));
}

TEST(MicrostructureResolution, AStrutLatticeIsResolvedOnlyWithEnoughVoxelsAcrossItsStruts)
{
    // The cubic family with struts of a fifth of the cell, voxelized coarsely and finely.
    const matter::FamilyInstance cubic{"cubic", {{"cellSize", 1e-3}, {"strutDiameter", 0.2e-3}}};
    auto coarse = generateRve(matter::rveSpecification({cubic}, 10).value());
    auto fine = generateRve(matter::rveSpecification({cubic}, 40).value());
    ASSERT_TRUE(coarse) << coarse.message();
    ASSERT_TRUE(fine) << fine.message();
    const ResolutionReport rc = resolutionOf(coarse.value()), rf = resolutionOf(fine.value());
    // Two voxels across a strut: not resolved. Eight: resolved.
    EXPECT_LT(rc.phases[1].thicknessVoxels, 3.0);
    EXPECT_FALSE(rc.phases[1].resolved);
    EXPECT_FALSE(rc.resolved);
    EXPECT_GT(rf.phases[1].thicknessVoxels, 5.0);
    EXPECT_TRUE(rf.phases[1].resolved);
    // The measured thickness is of the order of the strut's diameter (a round strut's mean chord is below it).
    EXPECT_GT(rf.phases[1].thickness, 0.6 * 0.2e-3);
    EXPECT_LT(rf.phases[1].thickness, 1.05 * 0.2e-3);
    // The pores are wide, and the struts and pores share one interface.
    EXPECT_TRUE(rf.phases[0].resolved);
    ASSERT_EQ(rf.interfaces.size(), 1u);
    // The staircase overestimates the strut surface: above the smooth 3 pi d a minus the nodes, below 1.6 times it.
    const double smooth = 3.0 * 3.14159265358979 * 0.2e-3 * 1e-3;
    EXPECT_GT(rf.interfaces[0].area, 0.8 * smooth);
    EXPECT_LT(rf.interfaces[0].area, 1.6 * smooth);
}

TEST(MicrostructureResolution, TheLocalFieldsOfALaminateAreTheSeriesAndParallelFields)
{
    const VoxelRve rve = layered(1);
    const double ka = 10.0, kb = 1.0;
    const PotentialProblem p = problemOf(rve, {ka, kb});
    // Across the layers: one flux everywhere, k_h G with 1 / k_h = 0.25 / ka + 0.75 / kb; the
    // gradient in each layer is that flux over its conductivity.
    const double kh = 1.0 / (0.25 / ka + 0.75 / kb);
    auto across = periodicLocalFields(p, {0.0, 0.0, 1.0});
    ASSERT_TRUE(across) << across.message();
    for (size_t v = 0; v < rve.count(); ++v) {
        const double k = rve.phase[v] == 0 ? ka : kb;
        EXPECT_NEAR(across.value().flux[v].z(), kh, 1e-8);
        EXPECT_NEAR(across.value().gradient[v].z(), kh / k, 1e-8);
    }
    EXPECT_NEAR(across.value().meanGradient.z(), 1.0, 1e-10);
    EXPECT_NEAR(across.value().meanFlux.z(), kh, 1e-8);
    // Along the layers: one gradient everywhere, and each layer's own flux.
    auto along = periodicLocalFields(p, {1.0, 0.0, 0.0});
    ASSERT_TRUE(along) << along.message();
    for (size_t v = 0; v < rve.count(); ++v) {
        EXPECT_NEAR(along.value().gradient[v].x(), 1.0, 1e-9);
        EXPECT_NEAR(along.value().flux[v].x(), rve.phase[v] == 0 ? ka : kb, 1e-8);
    }
    EXPECT_NEAR(along.value().largestFlux, ka, 1e-8);
    EXPECT_EQ(rve.phase[along.value().largestFluxVoxel], 0);
    // The averages agree with the homogenization of the same cell.
    auto effective = homogenize(p, Boundary::Periodic);
    ASSERT_TRUE(effective);
    EXPECT_NEAR(along.value().meanFlux.x(), effective.value().effective(0, 0), 1e-8);
    // Refused: a tensor that is not positive definite, a cell that is not periodic.
    PotentialProblem bad = p;
    bad.K[0] = Eigen::Matrix3d::Zero();
    EXPECT_FALSE(periodicLocalFields(bad, {1.0, 0.0, 0.0}));
    bad = p;
    bad.periodic = false;
    EXPECT_FALSE(periodicLocalFields(bad, {1.0, 0.0, 0.0}));
}

TEST(MicrostructureResolution, TheFieldInsideASphereApproachesTheMaxwellValueAsTheVoxelsShrink)
{
    // One conducting sphere (k = 10) in a matrix (k = 1), 3 % of the cell. Inside an isolated
    // sphere the gradient is uniform, 3 k_m / (k_i + 2 k_m) G; in a cubic array the neighbours
    // change it to 3 k_m / (k_i + 2 k_m - f (k_i - k_m)) G to first order in f (Maxwell Garnett).
    // A voxel model smears the interface over a voxel, so the sphere polarizes a little less:
    // the field inside is above that value, and closer to it with finer voxels.
    auto interiorGradient = [](int n, double& fraction, bool& resolved) {
        auto rve = generateRve({{"generator", "spheres"}, {"voxels", {n, n, n}}, {"size", {1.0, 1.0, 1.0}}, {"phases", {"matrix", "sphere"}},
                                {"matrix", 0}, {"inclusion", 1}, {"radius", 0.19}, {"volumeFraction", 0.03}, {"seed", 1}});
        EXPECT_TRUE(rve) << rve.message();
        const VoxelRve& cell = rve.value();
        fraction = cell.volumeFractions()[1];
        resolved = resolutionOf(cell).phases[1].resolved;
        auto fields = periodicLocalFields(problemOf(cell, {1.0, 10.0}), {1.0, 0.0, 0.0}, 1e-9);
        EXPECT_TRUE(fields) << fields.message();
        // The interior: the sphere's voxels at least a sixth of its diameter from the matrix (the
        // voxels at the staircase surface mix the two sides).
        std::vector<char> core(cell.count(), 0);
        for (size_t v = 0; v < cell.count(); ++v)
            core[v] = cell.phase[v] == 1;
        for (int pass = 0; pass < n / 16 + 1; ++pass) {
            std::vector<char> next = core;
            for (int k = 0; k < n; ++k)
                for (int j = 0; j < n; ++j)
                    for (int i = 0; i < n; ++i) {
                        const int around[6][3] = {{i + 1, j, k}, {i - 1, j, k}, {i, j + 1, k}, {i, j - 1, k}, {i, j, k + 1}, {i, j, k - 1}};
                        for (const auto& a : around)
                            if (!core[cell.index((a[0] + n) % n, (a[1] + n) % n, (a[2] + n) % n)])
                                next[cell.index(i, j, k)] = 0;
                    }
            core = next;
        }
        Eigen::Vector3d inside = Eigen::Vector3d::Zero();
        size_t count = 0;
        for (size_t v = 0; v < cell.count(); ++v)
            if (core[v]) {
                inside += fields.value().gradient[v];
                ++count;
            }
        EXPECT_GE(count, 8u);
        EXPECT_EQ(cell.phase[fields.value().largestFluxVoxel], 1);  // the flux is largest inside the sphere
        EXPECT_NEAR(fields.value().meanGradient.x(), 1.0, 1e-9);
        return Eigen::Vector3d(inside / static_cast<double>(count));
    };
    double fCoarse = 0.0, fFine = 0.0;
    bool resolvedCoarse = false, resolvedFine = false;
    const Eigen::Vector3d coarse = interiorGradient(16, fCoarse, resolvedCoarse);
    const Eigen::Vector3d fine = interiorGradient(48, fFine, resolvedFine);
    const double maxwellCoarse = 3.0 / (12.0 - 9.0 * fCoarse), maxwellFine = 3.0 / (12.0 - 9.0 * fFine);
    EXPECT_TRUE(resolvedFine);
    EXPECT_GT(coarse.x(), maxwellCoarse);
    EXPECT_GT(fine.x(), maxwellFine);
    EXPECT_LT(fine.x() - maxwellFine, coarse.x() - maxwellCoarse);
    EXPECT_NEAR(fine.x(), maxwellFine, 0.05 * maxwellFine);
    EXPECT_NEAR(fine.y(), 0.0, 0.01);
}
