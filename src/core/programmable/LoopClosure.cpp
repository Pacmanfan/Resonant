#include "programmable/LoopClosure.h"

#include "programmable/Configurations.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::programmable {

namespace {

Mat4 poseOf(const std::map<std::string, Mat4>& poses, const std::string& id)
{
    return id == kGround ? Mat4::Identity() : poses.at(id);
}

Vec3 point(const Mat4& pose, const Vec3& local) { return pose.topLeftCorner<3, 3>() * local + pose.topRightCorner<3, 1>(); }
Vec3 direction(const Mat4& pose, const Vec3& local) { return (pose.topLeftCorner<3, 3>() * local).normalized(); }

bool parallel(const GeometricConstraint& c) { return c.kind == ConstraintKind::Angle && std::abs(c.value) < 1e-12; }

// The independent equations a constraint states.
int equationsOf(const GeometricConstraint& c)
{
    switch (c.kind) {
    case ConstraintKind::Coincident: return 3;
    case ConstraintKind::Distance: return 1;
    case ConstraintKind::PointOnLine: return 2;
    case ConstraintKind::Angle: return parallel(c) ? 2 : 1;
    case ConstraintKind::Contact: return 0;
    }
    return 0;
}

// The residual rows of every equality constraint, in order; `perConstraint` receives the
// largest row of each.
Eigen::VectorXd rows(const Structure& s, const std::map<std::string, Mat4>& poses, std::vector<double>* perConstraint)
{
    std::vector<double> r;
    for (const GeometricConstraint& c : s.constraints) {
        if (c.kind == ConstraintKind::Contact)
            continue;
        const Mat4 A = poseOf(poses, c.a), B = poseOf(poses, c.b);
        const Vec3 d = point(A, c.pointA) - point(B, c.pointB);
        double largest = 0;
        auto push = [&](double x) {
            r.push_back(x);
            largest = std::max(largest, std::abs(x));
        };
        switch (c.kind) {
        case ConstraintKind::Coincident:
            for (int i = 0; i < 3; ++i)
                push(d(i));
            break;
        case ConstraintKind::Distance: push(d.norm() - c.value); break;
        case ConstraintKind::PointOnLine: {
            const Vec3 u = direction(B, c.axisB);
            const Vec3 perpendicular = d - d.dot(u) * u;
            for (int i = 0; i < 3; ++i)
                push(perpendicular(i));
            break;
        }
        case ConstraintKind::Angle: {
            const Vec3 ua = direction(A, c.axisA), ub = direction(B, c.axisB);
            if (parallel(c)) {
                const Vec3 x = ua.cross(ub);
                for (int i = 0; i < 3; ++i)
                    push(x(i));
                if (ua.dot(ub) < 0)  // antiparallel axes satisfy the cross product, not the constraint
                    largest = std::max(largest, M_PI);
            } else {
                push(std::atan2(ua.cross(ub).norm(), ua.dot(ub)) - c.value);
            }
            break;
        }
        case ConstraintKind::Contact: break;
        }
        if (perConstraint)
            perConstraint->push_back(largest);
    }
    return Eigen::Map<Eigen::VectorXd>(r.data(), static_cast<Eigen::Index>(r.size()));
}

const char* unitOf(const GeometricConstraint& c) { return c.kind == ConstraintKind::Angle ? "rad" : "m"; }

}  // namespace

Result<std::vector<ConstraintResidual>> constraintResiduals(const Structure& s, const ConfigurationState& state, double tolerance)
{
    using R = Result<std::vector<ConstraintResidual>>;
    auto poses = placeComponents(s, state);
    if (!poses)
        return R::failure(poses.message());
    std::vector<double> largest;
    rows(s, poses.value(), &largest);
    std::vector<ConstraintResidual> out;
    std::size_t k = 0;
    for (const GeometricConstraint& c : s.constraints) {
        if (c.kind == ConstraintKind::Contact) {
            const Mat4 A = poseOf(poses.value(), c.a), B = poseOf(poses.value(), c.b);
            const double gap = direction(B, c.axisB).dot(point(A, c.pointA) - point(B, c.pointB)) - c.value;
            out.push_back({c.id, gap, "m", gap >= -tolerance});
            continue;
        }
        out.push_back({c.id, largest[k], unitOf(c), largest[k] <= tolerance});
        ++k;
    }
    return out;
}

Result<Eigen::VectorXd> closureEquations(const Structure& s, const ConfigurationState& state)
{
    auto poses = placeComponents(s, state);
    if (!poses)
        return Result<Eigen::VectorXd>::failure(poses.message());
    return rows(s, poses.value(), nullptr);
}

Result<Closure> closeLoops(const Structure& s, const ConfigurationState& guess, double tolerance)
{
    using R = Result<Closure>;
    Closure out;
    out.state = guess;
    std::vector<const Joint*> passive;
    for (const Joint& j : s.joints)
        if (j.kind != JointKind::Fixed && j.mechanism.empty()) {
            if (!guess.joints.count(j.id))
                return R::failure(j.id + ": has no coordinate");
            passive.push_back(&j);
        }
    for (const GeometricConstraint& c : s.constraints)
        out.equations += equationsOf(c);
    out.unknowns = static_cast<int>(passive.size());
    const int n = out.unknowns;

    auto evaluate = [&](const Eigen::VectorXd& x, Eigen::VectorXd& r) -> bool {
        ConfigurationState st = out.state;
        for (int i = 0; i < n; ++i)
            st.joints[passive[i]->id] = x(i);
        auto poses = placeComponents(s, st);
        if (!poses)
            return false;
        r = rows(s, poses.value(), nullptr);
        return true;
    };
    Eigen::VectorXd x(n);
    for (int i = 0; i < n; ++i)
        x(i) = std::clamp(guess.joints.at(passive[i]->id), passive[i]->lower, passive[i]->upper);
    auto clamp = [&](Eigen::VectorXd& v) {
        for (int i = 0; i < n; ++i)
            v(i) = std::clamp(v(i), passive[i]->lower, passive[i]->upper);
    };
    auto jacobian = [&](const Eigen::VectorXd& at, Eigen::Index m) {
        Eigen::MatrixXd J(m, n);
        for (int i = 0; i < n; ++i) {
            const double h = 1e-7;
            Eigen::VectorXd xp = at, xm = at;
            xp(i) += h;
            xm(i) -= h;
            Eigen::VectorXd rp, rm;
            evaluate(xp, rp);
            evaluate(xm, rm);
            J.col(i) = (rp - rm) / (2 * h);
        }
        return J;
    };

    Eigen::VectorXd r;
    if (!evaluate(x, r))
        return R::failure("the state cannot be placed");
    double lambda = 1e-3;
    if (r.size() > 0 && n > 0) {
        for (out.iterations = 0; out.iterations < 200; ++out.iterations) {
            if (r.lpNorm<Eigen::Infinity>() <= tolerance)
                break;
            const Eigen::MatrixXd J = jacobian(x, r.size());
            const Eigen::MatrixXd A = J.transpose() * J;
            const Eigen::VectorXd g = J.transpose() * r;
            bool improved = false;
            while (lambda < 1e12) {
                Eigen::MatrixXd D = A;
                for (int i = 0; i < n; ++i)
                    D(i, i) += lambda * (A(i, i) + 1e-12);
                Eigen::VectorXd step = D.ldlt().solve(-g);
                Eigen::VectorXd candidate = x + step;
                clamp(candidate);
                Eigen::VectorXd rc;
                if (evaluate(candidate, rc) && rc.squaredNorm() < r.squaredNorm()) {
                    x = candidate;
                    r = rc;
                    lambda = std::max(lambda / 3, 1e-12);
                    improved = true;
                    break;
                }
                lambda *= 4;
            }
            if (!improved)
                break;
        }
    }
    for (int i = 0; i < n; ++i)
        out.state.joints[passive[i]->id] = x(i);
    out.residual = r.size() ? r.lpNorm<Eigen::Infinity>() : 0.0;
    if (r.size() > 0 && n > 0) {
        const Eigen::MatrixXd J = jacobian(x, r.size());
        Eigen::JacobiSVD<Eigen::MatrixXd> svd(J);
        const Eigen::VectorXd sv = svd.singularValues();
        const double threshold = 1e-7 * std::max(1.0, sv.size() ? sv(0) : 0.0);
        out.rank = static_cast<int>((sv.array() > threshold).count());
    }
    out.mobility = n - out.rank;
    out.redundant = std::max(0, out.equations - out.rank);
    auto residuals = constraintResiduals(s, out.state, tolerance);
    if (!residuals)
        return R::failure(residuals.message());
    out.residuals = residuals.take();
    bool equalities = true;
    for (std::size_t i = 0; i < out.residuals.size(); ++i) {
        const GeometricConstraint& c = s.constraints[i];
        if (c.kind == ConstraintKind::Contact) {
            if (!out.residuals[i].satisfied)
                out.violatedContacts.push_back(c.id);
        } else if (!out.residuals[i].satisfied) {
            equalities = false;
        }
    }
    out.closed = equalities;
    if (out.closed)
        out.message = out.unknowns ? "the loops close" : "no passive joint to solve";
    else
        out.message = "the loops do not close within the joint limits: the largest residual is " + std::to_string(out.residual);
    return out;
}

}  // namespace resonant::programmable
