#include "mechanics/Eigensolver.h"

#include "mechanics/SparseLdlt.h"

#include <Eigen/Eigenvalues>
#include <Eigen/SparseLU>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

namespace resonant::mechanics {
namespace {

// Backward error ||K x - lambda M x|| / ((||K|| + |lambda| ||M||) ||x||),
// norms as largest column sums. Unlike ||r|| / ||K x|| it is meaningful for
// rigid-body modes, where K x is itself only rounding.
double norm1(const Eigen::SparseMatrix<double>& a)
{
    double largest = 0.0;
    for (Eigen::Index c = 0; c < a.outerSize(); ++c) {
        double sum = 0.0;
        for (Eigen::SparseMatrix<double>::InnerIterator it(a, c); it; ++it)
            sum += std::abs(it.value());
        largest = std::max(largest, sum);
    }
    return largest;
}

double residual(const Eigen::SparseMatrix<double>& k, const Eigen::SparseMatrix<double>& m, double lambda, const Eigen::VectorXd& x,
                double kNorm, double mNorm)
{
    const double scale = (kNorm + std::abs(lambda) * mNorm) * x.norm();
    return scale > 0.0 ? (k * x - lambda * (m * x)).norm() / scale : 0.0;
}

}  // namespace

Result<EigenSolution> lowestEigenpairs(const Eigen::SparseMatrix<double>& k, const Eigen::SparseMatrix<double>& m, int count,
                                       double shift, double tolerance, JobContext* context, bool forceIterative)
{
    using Failure = Result<EigenSolution>;
    const auto n = k.rows();
    if (n == 0)
        return Failure::failure("the structure has no free degrees of freedom");
    count = std::clamp<int>(count, 1, static_cast<int>(n));
    EigenSolution out;
    const double kNorm = norm1(k), mNorm = norm1(m);

    if (!forceIterative && static_cast<size_t>(n) <= kDenseEigenLimit) {
        const Eigen::MatrixXd denseK(k), denseM(m);
        Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(denseK, denseM);
        if (solver.info() != Eigen::Success)
            return Failure::failure("the dense eigenvalue solver did not converge");
        out.values = solver.eigenvalues().head(count);
        out.vectors = solver.eigenvectors().leftCols(count);
        out.method = "dense generalized symmetric eigensolver (all " + std::to_string(n) + " eigenpairs)";
    } else {
        // Factor K - sigma M once (SparseLdlt: Eigen's simplicial LDL^T, asking the job between rows whether to
        // stop; on a converged mesh the factorization is the longest single step of the solve, REQ-CHAT-20261204-009).
        const Eigen::SparseMatrix<double> a = k - shift * m;
        SparseLdlt ldlt;
        const SparseLdlt::Outcome factored = ldlt.compute(a, context);
        if (factored == SparseLdlt::Outcome::Cancelled)
            return Failure::failure("cancelled");
        Eigen::SparseLU<Eigen::SparseMatrix<double>> lu;
        const bool useLu = factored != SparseLdlt::Outcome::Factorized;
        if (useLu) {
            lu.compute(a);
            if (lu.info() != Eigen::Success)
                return Failure::failure("K - sigma M could not be factorized: the shift is an eigenvalue or the model is invalid");
        }
        const auto applyInverse = [&](const Eigen::VectorXd& v) -> Eigen::VectorXd {
            if (useLu)
                return lu.solve(v);
            return ldlt.solve(v);
        };

        // One Lanczos run in the M inner product, its Krylov basis kept M-orthogonal to the locked
        // vectors (deflation): the `want` Ritz pairs nearest the shift, converged to the tolerance
        // or as far as the full space allows.
        struct Pairs {
            std::vector<double> values;
            std::vector<Eigen::VectorXd> vectors;
            int basisSize = 0;
        };
        const auto lanczos = [&](const Eigen::VectorXd& seed, const Eigen::MatrixXd& locked, const Eigen::MatrixXd& mLocked, int want,
                                 Pairs& found) -> Status {
            const auto deflate = [&](Eigen::VectorXd& w) {
                if (locked.cols() > 0)
                    w -= locked * (mLocked.transpose() * w);
            };
            const int room = static_cast<int>(n - locked.cols());
            if (room <= 0 || want <= 0)
                return Status::success();
            want = std::min(want, room);
            int basis = std::min<int>(room, std::max(2 * want + 20, 40));
            Eigen::VectorXd start = seed;
            for (int pass = 0; pass < 2; ++pass)
                deflate(start);
            for (;;) {
                Eigen::MatrixXd q(n, basis + 1), mq(n, basis + 1);
                std::vector<double> alpha, beta;
                const double norm = std::sqrt(std::max(0.0, start.dot(m * start)));
                if (!(norm > 0.0))
                    return Status::success();
                q.col(0) = start / norm;
                mq.col(0) = m * q.col(0);
                int built = 0;
                bool invariant = false;  // the Krylov space closed: a larger basis from the same start adds nothing
                for (int j = 0; j < basis; ++j) {
                    if (context && context->cancelRequested())
                        return Status::failure("cancelled");
                    Eigen::VectorXd w = applyInverse(mq.col(j));
                    const double diagonal = w.dot(mq.col(j));
                    alpha.push_back(diagonal);
                    // Full re-orthogonalization against the basis and the locked vectors, twice ("twice is enough").
                    for (int pass = 0; pass < 2; ++pass) {
                        w -= q.leftCols(j + 1) * (mq.leftCols(j + 1).transpose() * w);
                        deflate(w);
                    }
                    const double b = std::sqrt(std::max(0.0, w.dot(m * w)));
                    built = j + 1;
                    beta.push_back(b);
                    invariant = b < 1e-14 * std::abs(diagonal);
                    if (invariant || j + 1 == basis)
                        break;
                    q.col(j + 1) = w / b;
                    mq.col(j + 1) = m * q.col(j + 1);
                }
                Eigen::MatrixXd t = Eigen::MatrixXd::Zero(built, built);
                for (int j = 0; j < built; ++j) {
                    t(j, j) = alpha[static_cast<size_t>(j)];
                    if (j + 1 < built)
                        t(j, j + 1) = t(j + 1, j) = beta[static_cast<size_t>(j)];
                }
                Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> tri(t);
                // Largest theta = eigenvalue nearest above the shift.
                std::vector<int> order(static_cast<size_t>(built));
                std::iota(order.begin(), order.end(), 0);
                std::sort(order.begin(), order.end(), [&](int x, int y) { return tri.eigenvalues()(x) > tri.eigenvalues()(y); });
                const int take = std::min(want, built);
                found = Pairs{};
                bool converged = true;
                for (int r = 0; r < take; ++r) {
                    if (context && context->cancelRequested())
                        return Status::failure("cancelled");
                    const double theta = tri.eigenvalues()(order[static_cast<size_t>(r)]);
                    Eigen::VectorXd x = q.leftCols(built) * tri.eigenvectors().col(order[static_cast<size_t>(r)]);
                    x /= std::sqrt(x.dot(m * x));
                    found.values.push_back(shift + 1.0 / theta);
                    found.vectors.push_back(x);
                    if (residual(k, m, found.values.back(), x, kNorm, mNorm) > tolerance)
                        converged = false;
                }
                found.basisSize = built;
                if ((converged && take == want) || basis >= room || invariant)
                    return Status::success();
                basis = std::min<int>(room, 2 * basis);
            }
        };
        std::mt19937 random(12345);  // a fixed start: reproducible results
        std::uniform_real_distribution<double> uniform(-1.0, 1.0);
        const auto randomVector = [&]() {
            Eigen::VectorXd v(n);
            for (Eigen::Index i = 0; i < n; ++i)
                v(i) = uniform(random);
            return v;
        };
        Pairs accepted;
        if (Status s = lanczos(randomVector(), Eigen::MatrixXd(n, 0), Eigen::MatrixXd(n, 0), count, accepted); !s)
            return Failure::failure(s.message());
        // A single Krylov space holds one direction of each distinct eigenvalue: members of a degenerate
        // cluster (rigid-body modes, the pairs of symmetric bodies) beyond the first would be missing while
        // the next distinct eigenvalues fill the count. Restart from a fresh vector deflated against every
        // accepted pair (the same factorization): an eigenvalue below the largest accepted one is a missing
        // member. Each restart adds one more member of every incomplete cluster; repeat until a deflated run
        // finds none (a cluster of multiplicity p needs at most p - 1 restarts that add members, then one more).
        constexpr int kMaxRestarts = 12;
        int restarts = 0, added = 0;
        bool complete = false;
        while (!complete && restarts < kMaxRestarts) {
            if (accepted.vectors.empty() || static_cast<Eigen::Index>(accepted.vectors.size()) >= n) {
                complete = true;
                continue;
            }
            const double largest = *std::max_element(accepted.values.begin(), accepted.values.end());
            const double gap = 1e-9 * std::max(std::abs(largest), std::abs(shift)) + 1e-300;
            Eigen::MatrixXd locked(n, static_cast<Eigen::Index>(accepted.vectors.size()));
            for (size_t c = 0; c < accepted.vectors.size(); ++c)
                locked.col(static_cast<Eigen::Index>(c)) = accepted.vectors[c];
            if (context && context->cancelRequested())
                return Failure::failure("cancelled");
            const Eigen::MatrixXd mLocked = m * locked;
            Pairs extra;
            ++restarts;
            if (Status s = lanczos(randomVector(), locked, mLocked, count, extra); !s)
                return Failure::failure(s.message());
            bool any = false;
            for (size_t r = 0; r < extra.values.size(); ++r)
                if (extra.values[r] < largest - gap
                    && residual(k, m, extra.values[r], extra.vectors[r], kNorm, mNorm) <= std::max(tolerance, 1e-6)) {
                    accepted.values.push_back(extra.values[r]);
                    accepted.vectors.push_back(extra.vectors[r]);
                    any = true;
                    ++added;
                }
            accepted.basisSize += extra.basisSize;
            if (!any) {
                complete = true;
                continue;
            }
            // Keep the lowest `count`.
            std::vector<size_t> order(accepted.values.size());
            std::iota(order.begin(), order.end(), size_t(0));
            std::sort(order.begin(), order.end(), [&](size_t x, size_t y) { return accepted.values[x] < accepted.values[y]; });
            Pairs kept;
            kept.basisSize = accepted.basisSize;
            for (size_t r = 0; r < std::min<size_t>(order.size(), static_cast<size_t>(count)); ++r) {
                kept.values.push_back(accepted.values[order[r]]);
                kept.vectors.push_back(accepted.vectors[order[r]]);
            }
            accepted = std::move(kept);
        }
        out.values.resize(static_cast<Eigen::Index>(accepted.values.size()));
        out.vectors.resize(n, static_cast<Eigen::Index>(accepted.values.size()));
        for (size_t r = 0; r < accepted.values.size(); ++r) {
            out.values(static_cast<Eigen::Index>(r)) = accepted.values[r];
            out.vectors.col(static_cast<Eigen::Index>(r)) = accepted.vectors[r];
        }
        out.basisSize = accepted.basisSize;
        // Ascending order.
        std::vector<int> order(static_cast<size_t>(out.values.size()));
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](int x, int y) { return out.values(x) < out.values(y); });
        Eigen::VectorXd values(out.values.size());
        Eigen::MatrixXd vectors(n, out.values.size());
        for (size_t r = 0; r < order.size(); ++r) {
            values(static_cast<Eigen::Index>(r)) = out.values(order[r]);
            vectors.col(static_cast<Eigen::Index>(r)) = out.vectors.col(order[r]);
        }
        out.values = values;
        out.vectors = vectors;
        out.method = "shift-invert Lanczos with full re-orthogonalization (" + std::to_string(out.basisSize)
                     + " Lanczos vectors, one sparse factorization; " + std::to_string(restarts) + " deflated restart(s) added "
                     + std::to_string(added) + " member(s) of degenerate clusters)";
        if (!complete)
            out.method += "; the restart limit was reached: a degenerate cluster may be incomplete";
    }
    for (Eigen::Index r = 0; r < out.values.size(); ++r) {
        if (context && context->cancelRequested())
            return Failure::failure("cancelled");
        // A sign convention for reproducible shapes: the largest component positive.
        Eigen::Index largest = 0;
        out.vectors.col(r).cwiseAbs().maxCoeff(&largest);
        if (out.vectors(largest, r) < 0.0)
            out.vectors.col(r) *= -1.0;
        out.residuals.push_back(residual(k, m, out.values(r), out.vectors.col(r), kNorm, mNorm));
    }
    return out;
}

}  // namespace resonant::mechanics
