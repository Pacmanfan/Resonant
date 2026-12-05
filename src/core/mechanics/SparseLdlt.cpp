#include "mechanics/SparseLdlt.h"

#include <Eigen/OrderingMethods>

#include <algorithm>
#include <vector>

namespace resonant::mechanics {

SparseLdlt::Outcome SparseLdlt::compute(const Eigen::SparseMatrix<double>& a, JobContext* context)
{
    using Sparse = Eigen::SparseMatrix<double>;
    factorized_ = false;
    const int n = static_cast<int>(a.rows());
    const auto stop = [context] { return context && context->cancelRequested(); };

    // The ordering of the full symmetric pattern, and the permuted matrix's upper triangle (column k: rows i <= k).
    {
        const Sparse full = a.selfadjointView<Eigen::Lower>();
        Eigen::AMDOrdering<int> amd;
        amd(full, pinv_);
    }
    p_ = pinv_.inverse();
    Sparse ap(n, n);
    ap.selfadjointView<Eigen::Upper>() = a.selfadjointView<Eigen::Lower>().twistedBy(p_);
    if (stop())
        return Outcome::Cancelled;

    // Symbolic: the elimination tree (parent) and the number of entries in each column of L. Row k of L
    // holds every node reached from the entries of A(0:k-1, k) by walking up the tree until a node
    // already marked for row k.
    const size_t size = static_cast<size_t>(n);
    std::vector<int> parent(size, -1), count(size, 0), mark(size, -1);
    for (int k = 0; k < n; ++k) {
        mark[static_cast<size_t>(k)] = k;
        for (Sparse::InnerIterator it(ap, k); it; ++it)
            for (int i = static_cast<int>(it.index()); i < k && mark[static_cast<size_t>(i)] != k; i = parent[static_cast<size_t>(i)]) {
                if (parent[static_cast<size_t>(i)] == -1)
                    parent[static_cast<size_t>(i)] = k;
                ++count[static_cast<size_t>(i)];
                mark[static_cast<size_t>(i)] = k;
            }
    }
    if (stop())
        return Outcome::Cancelled;
    l_.resize(n, n);
    int* lp = l_.outerIndexPtr();
    lp[0] = 0;
    for (int k = 0; k < n; ++k)
        lp[k + 1] = lp[k] + count[static_cast<size_t>(k)];
    l_.resizeNonZeros(lp[n]);
    int* li = l_.innerIndexPtr();
    double* lx = l_.valuePtr();
    d_.resize(n);

    // Numeric, one row of L at a time. y holds A(0:k, k) scattered, then the solution of
    // L(0:k-1, 0:k-1) D y = A(0:k-1, k) over the row's pattern (in topological order, from the tree).
    std::vector<double> y(size, 0.0);
    std::vector<int> pattern(size, 0);
    std::fill(mark.begin(), mark.end(), -1);
    std::fill(count.begin(), count.end(), 0);
    for (int k = 0; k < n; ++k) {
        if (stop())
            return Outcome::Cancelled;
        int top = n;
        mark[static_cast<size_t>(k)] = k;
        for (Sparse::InnerIterator it(ap, k); it; ++it) {
            int i = static_cast<int>(it.index());
            if (i > k)
                continue;
            y[static_cast<size_t>(i)] += it.value();
            int length = 0;
            for (; mark[static_cast<size_t>(i)] != k; i = parent[static_cast<size_t>(i)]) {
                pattern[static_cast<size_t>(length++)] = i;
                mark[static_cast<size_t>(i)] = k;
            }
            while (length > 0)
                pattern[static_cast<size_t>(--top)] = pattern[static_cast<size_t>(--length)];
        }
        double pivot = y[static_cast<size_t>(k)];
        y[static_cast<size_t>(k)] = 0.0;
        for (; top < n; ++top) {
            const int i = pattern[static_cast<size_t>(top)];
            const double yi = y[static_cast<size_t>(i)];
            y[static_cast<size_t>(i)] = 0.0;
            const double lki = yi / d_[i];
            const int end = lp[i] + count[static_cast<size_t>(i)];
            int p = lp[i];
            for (; p < end; ++p)
                y[static_cast<size_t>(li[p])] -= lx[p] * yi;
            pivot -= lki * yi;
            li[p] = k;  // L(k, i), appended to column i
            lx[p] = lki;
            ++count[static_cast<size_t>(i)];
        }
        d_[k] = pivot;
        if (pivot == 0.0)
            return Outcome::ZeroPivot;
    }
    factorized_ = true;
    return Outcome::Factorized;
}

Eigen::VectorXd SparseLdlt::solve(const Eigen::VectorXd& b) const
{
    Eigen::VectorXd x = p_ * b;
    l_.triangularView<Eigen::UnitLower>().solveInPlace(x);
    x = d_.asDiagonal().inverse() * x;
    l_.transpose().triangularView<Eigen::UnitUpper>().solveInPlace(x);
    return pinv_ * x;
}

}  // namespace resonant::mechanics
