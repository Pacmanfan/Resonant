// The sparse LDL^T factorization of a symmetric matrix that a modal solve needs once,
// written out so that it can be stopped (REQ-CHAT-20261204-009).
//
// Method: the same as Eigen's SimplicialLDLT (Eigen 3.4), step for step - the approximate
// minimum degree ordering of the matrix's symmetric pattern (Eigen::AMDOrdering), the
// elimination tree and the column counts of L, then the up-looking factorization one row
// of L at a time (the row's pattern from the elimination tree, a sparse triangular solve
// for its values, the pivot D(k) last) - and the same solve (P, unit lower L, D^-1, L^T,
// P^-1). The arithmetic is done in the same order, so the factors and the solutions are
// bit for bit Eigen's (MechanicalSparseLdlt.* compares them). The difference: between
// rows it asks the job's context whether to stop, so a cancelled modal solve on a large
// mesh (the converged hand bell: 31680 unknowns, 13 million entries in L, seconds of
// factorization) ends within one row instead of after the whole factorization.
//
// Like SimplicialLDLT it needs no positive definiteness: it fails only on a pivot that is
// exactly zero (the caller then falls back to a sparse LU, as before).
#pragma once

#include "simulation/Job.h"

#include <Eigen/Core>
#include <Eigen/Sparse>

namespace resonant::mechanics {

class SparseLdlt {
public:
    enum class Outcome { Factorized, ZeroPivot, Cancelled };

    // Factorizes the symmetric matrix whose lower triangle `a` holds (the upper is not read). The
    // context, when given, is asked between rows whether to stop.
    Outcome compute(const Eigen::SparseMatrix<double>& a, JobContext* context = nullptr);
    bool factorized() const { return factorized_; }
    // x with A x = b; only after a factorization that succeeded.
    Eigen::VectorXd solve(const Eigen::VectorXd& b) const;

    const Eigen::VectorXd& vectorD() const { return d_; }
    const Eigen::SparseMatrix<double>& matrixL() const { return l_; }  // unit lower, the diagonal not stored
    Eigen::Index rows() const { return d_.size(); }

private:
    Eigen::PermutationMatrix<Eigen::Dynamic, Eigen::Dynamic, int> p_, pinv_;
    Eigen::SparseMatrix<double> l_;
    Eigen::VectorXd d_;
    bool factorized_ = false;
};

}  // namespace resonant::mechanics
