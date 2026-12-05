// Cancelling the struck bell's calculation (REQ-CHAT-20261204-009; RES-BELLDEMO-010, RES-MECH-006).
//
// - The sparse factorization a modal solve needs (mechanics::SparseLdlt) is Eigen's simplicial LDL^T
//   bit for bit - the factors and the solutions - on the hand bell's own shifted stiffness and on an
//   indefinite matrix, and it stops at the row after a cancellation; the eigensolver built on it
//   returns "cancelled".
// - Every long part of the struck bell's calculation - the eigensolve, the strike, each partial's
//   full-wave runs on both grids, the sound in time, the chains and the readings - asks the job
//   whether to stop. Cancelled at a check in the middle of any part, the calculation fails with
//   "cancelled" and does nothing more: no further progress, and only the few checks of the failure
//   path on its way out. The stop is measured by the calculation's own checks, never by a clock.
#include "coupling/BellDemonstration.h"
#include "coupling/HandBell.h"
#include "mechanics/Eigensolver.h"
#include "mechanics/LayeredSolid.h"
#include "mechanics/SparseLdlt.h"
#include "mechanics/StructuralModel.h"
#include "simulation/Job.h"
#include "HandBellFixture.h"

#include <Eigen/SparseCholesky>
#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

using namespace resonant;
using namespace resonant::coupling;

namespace {

// A job's context for the tests: counts the calculation's checks, answers "stop" from the n-th check on
// (0: never), and keeps the progress message current at every check and the reports after the stop.
class CountingContext final : public JobContext {
public:
    explicit CountingContext(long stopAt = 0) : stopAt_(stopAt) {}
    bool cancelRequested() const override
    {
        ++checks_;
        parts_.push_back(message_);
        return stopAt_ > 0 && checks_ >= stopAt_;
    }
    void reportProgress(double, std::string_view message) override
    {
        message_ = std::string(message);
        if (stopAt_ > 0 && checks_ >= stopAt_)
            ++reportsAfterStop_;
    }
    long checks() const { return checks_; }
    long reportsAfterStop() const { return reportsAfterStop_; }
    const std::vector<std::string>& parts() const { return parts_; }

private:
    long stopAt_;
    mutable long checks_ = 0;
    mutable std::vector<std::string> parts_;
    std::string message_;
    long reportsAfterStop_ = 0;
};

// The hand bell's shifted stiffness K - sigma M (as the modal solve factors it) on the coarse mesh.
Eigen::SparseMatrix<double> shiftedStiffness(double shiftFraction)
{
    auto body = handBellBody(hand_bell_test::coarseBell());
    EXPECT_TRUE(body.ok());
    auto mesh = mechanics::meshLayeredBody(body.value(), handBellSupports());
    EXPECT_TRUE(mesh.ok());
    const mechanics::SystemMatrices s = mechanics::assemble(mesh.value().structure);
    const double ratio = s.stiffness.diagonal().cwiseAbs().mean() / s.mass.diagonal().cwiseAbs().mean();
    return s.stiffness - shiftFraction * ratio * s.mass;
}

void expectSameFactorization(const Eigen::SparseMatrix<double>& a)
{
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> eigen(a);
    ASSERT_EQ(eigen.info(), Eigen::Success);
    mechanics::SparseLdlt ours;
    ASSERT_EQ(ours.compute(a), mechanics::SparseLdlt::Outcome::Factorized);
    // The same factors, entry for entry (values compared exactly: the same operations in the same order).
    const Eigen::SparseMatrix<double>& l = eigen.matrixL().nestedExpression();  // strictly lower: the unit diagonal is not stored
    ASSERT_EQ(ours.matrixL().nonZeros(), l.nonZeros());
    EXPECT_TRUE((ours.vectorD().array() == eigen.vectorD().array()).all());
    long differing = 0;
    for (Eigen::Index c = 0; c < l.outerSize(); ++c) {
        Eigen::SparseMatrix<double>::InnerIterator mine(ours.matrixL(), c);
        for (Eigen::SparseMatrix<double>::InnerIterator theirs(l, c); theirs; ++theirs, ++mine)
            differing += (!mine || mine.index() != theirs.index() || mine.value() != theirs.value()) ? 1 : 0;
    }
    EXPECT_EQ(differing, 0);
    // The same solutions, and they solve the system.
    const Eigen::VectorXd b = Eigen::VectorXd::LinSpaced(a.rows(), -1.0, 2.0);
    const Eigen::VectorXd x = ours.solve(b), y = eigen.solve(b);
    EXPECT_TRUE((x.array() == y.array()).all()) << (x - y).cwiseAbs().maxCoeff();
    const Eigen::SparseMatrix<double> full = a.selfadjointView<Eigen::Lower>();
    EXPECT_LT((full * x - b).norm() / b.norm(), 1e-9);
}

}  // namespace

TEST(MechanicalSparseLdlt, IsEigensSimplicialLdltBitForBit)
{
    // Positive definite (the shift below every eigenvalue, as the modal solve chooses it) and indefinite (above
    // the lowest ones): LDL^T needs no definiteness.
    expectSameFactorization(shiftedStiffness(-1e-4));
    expectSameFactorization(shiftedStiffness(2.0));
    // An exactly zero pivot is reported (the eigensolver then falls back to a sparse LU, as with Eigen's).
    Eigen::SparseMatrix<double> swap(2, 2);
    swap.insert(1, 0) = 1.0;
    swap.makeCompressed();
    mechanics::SparseLdlt ours;
    EXPECT_EQ(ours.compute(swap), mechanics::SparseLdlt::Outcome::ZeroPivot);
    EXPECT_FALSE(ours.factorized());
}

TEST(MechanicalSparseLdlt, StopsAtTheRowAfterACancellation)
{
    const Eigen::SparseMatrix<double> a = shiftedStiffness(-1e-4);
    CountingContext all;
    mechanics::SparseLdlt ours;
    ASSERT_EQ(ours.compute(a, &all), mechanics::SparseLdlt::Outcome::Factorized);
    // A check after the ordering, after the symbolic analysis and before every row.
    EXPECT_EQ(all.checks(), a.rows() + 2);
    for (const long at : {1L, 2L, 3L, all.checks() / 2, all.checks()}) {
        CountingContext stop(at);
        EXPECT_EQ(ours.compute(a, &stop), mechanics::SparseLdlt::Outcome::Cancelled) << at;
        EXPECT_EQ(stop.checks(), at);  // nothing after the check that said stop
        EXPECT_FALSE(ours.factorized());
    }
    // The eigensolver built on it: cancelled in its factorization, and in its Lanczos run.
    auto body = handBellBody(hand_bell_test::coarseBell());
    auto mesh = mechanics::meshLayeredBody(body.value(), handBellSupports());
    const mechanics::SystemMatrices s = mechanics::assemble(mesh.value().structure);
    for (const long at : {10L, a.rows() + 20}) {
        CountingContext stop(at);
        auto solved = mechanics::lowestEigenpairs(s.stiffness, s.mass, 12, -1e-4, 1e-8, &stop, true);
        ASSERT_FALSE(solved.ok());
        EXPECT_EQ(solved.message(), "cancelled");
        EXPECT_EQ(stop.checks(), at);
    }
}

// Every part of the struck bell's calculation is stopped at its next check. One run records which part
// each check belongs to; then, for every part, the calculation is cancelled at the middle check of that
// part and must end there.
TEST(StruckBellCancellation, EveryPartStopsAtItsNextCheck)
{
    const HandBell bell = hand_bell_test::coarseBell();
    const ElectricBellSystem system = ElectricBellSystem::reference();
    StruckBellOptions o;
    o.ringing.modes = 1;
    o.ringing.minimumFrequency = 500.0;  // the prime
    o.ringing.duration = 0.1;
    o.ringing.cellSize = 0.016;  // coarser than the sound needs: the test is about where it stops, not about the sound
    o.ringing.threads = 2;
    o.fieldU = 4;
    o.fieldW = 4;
    o.readings.sweepPoints = 9;
    o.readings.loadPoints = 5;
    o.readings.transientPeriods = 20;
    o.readings.transientSamples = 200;
    o.detailSamples = 1000;

    // The preview's parts, then the rest from the preview.
    CountingContext previewRun;
    auto preview = computeStruckBellPreview(system, bell, o, &previewRun);
    ASSERT_TRUE(preview.ok()) << preview.message();
    CountingContext restRun;
    auto full = computeStruckBellDemonstration(system, preview.value(), o, &restRun);
    ASSERT_TRUE(full.ok()) << full.message();

    // The checks of each part, by the progress message current at the check.
    const auto partsOf = [](const CountingContext& run) {
        std::map<std::string, std::vector<long>> parts;
        for (size_t i = 0; i < run.parts().size(); ++i)
            parts[run.parts()[i]].push_back(long(i) + 1);
        return parts;
    };
    const auto previewParts = partsOf(previewRun), restParts = partsOf(restRun);
    const auto has = [](const std::map<std::string, std::vector<long>>& parts, const std::string& text) {
        for (const auto& [message, checks] : parts)
            if (message.find(text) != std::string::npos && !checks.empty())
                return true;
        return false;
    };
    // Every long part asks: the eigensolve, the strike; each full-wave run (placing the bell on the grid and the
    // time stepping, on both grids), the sound in time, the chain the bell drives, the readings, the finely sampled
    // chains, the coupled response.
    EXPECT_TRUE(has(previewParts, "the bell's modes: the eigensolve"));
    EXPECT_TRUE(has(previewParts, "the clapper's strike"));
    EXPECT_TRUE(has(restParts, "the clapper's strike"));
    EXPECT_TRUE(has(restParts, "full-wave): the body and its sources on the grid"));
    EXPECT_TRUE(has(restParts, "full-wave): time stepping"));
    EXPECT_TRUE(has(restParts, "on the coarser grid: time stepping"));
    EXPECT_TRUE(has(restParts, "the sound in time"));
    EXPECT_TRUE(has(restParts, "the chain driven by the bell's sound"));
    EXPECT_TRUE(has(restParts, "the chain's readings"));
    EXPECT_TRUE(has(restParts, "the chain finely sampled"));
    EXPECT_TRUE(has(restParts, "the resonator and the cantilever across the band"));

    // Stopped in the middle of each part: it fails with "cancelled", reports nothing more, and asks only the
    // few checks of the failure path on its way out (no loop goes on).
    const auto stopsThere = [&](const std::map<std::string, std::vector<long>>& parts, bool inPreview) {
        for (const auto& [message, checks] : parts) {
            const long at = checks[checks.size() / 2];
            CountingContext stop(at);
            const auto r = inPreview ? computeStruckBellPreview(system, bell, o, &stop).message()
                                     : computeStruckBellDemonstration(system, preview.value(), o, &stop).message();
            EXPECT_EQ(r, "cancelled") << message;
            ASSERT_GE(stop.parts().size(), size_t(at));
            EXPECT_EQ(stop.parts()[size_t(at) - 1], message);  // stopped inside that part
            EXPECT_LE(stop.checks() - at, 6) << message;
            EXPECT_EQ(stop.reportsAfterStop(), 0) << message;
        }
    };
    stopsThere(previewParts, true);
    stopsThere(restParts, false);
}
