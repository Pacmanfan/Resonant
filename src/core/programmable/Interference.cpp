#include "programmable/Interference.h"

#include "programmable/Configurations.h"
#include "programmable/LoopClosure.h"
#include "programmable/StructureDesign.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <set>
#include <sstream>

namespace resonant::programmable {

using nlohmann::json;

namespace {

// The core of a shape (a sphere is a point, a capsule a segment) and its margin: the shape
// is the core grown by the margin.
double margin(const Shape& s)
{
    return (s.kind == ShapeKind::Sphere || s.kind == ShapeKind::Capsule) ? s.radius : 0.0;
}

Vec3 coreSupportLocal(const Shape& s, const Vec3& d)
{
    switch (s.kind) {
    case ShapeKind::Box:
        return {d.x() >= 0 ? s.halfExtents.x() : -s.halfExtents.x(), d.y() >= 0 ? s.halfExtents.y() : -s.halfExtents.y(),
                d.z() >= 0 ? s.halfExtents.z() : -s.halfExtents.z()};
    case ShapeKind::Capsule: return {d.x() >= 0 ? s.length / 2 : -s.length / 2, 0, 0};
    case ShapeKind::Cylinder: {
        const Vec3 radial(0, d.y(), d.z());
        const double n = radial.norm();
        Vec3 out(d.x() >= 0 ? s.length / 2 : -s.length / 2, 0, 0);
        if (n > 0)
            out += s.radius * radial / n;
        return out;
    }
    case ShapeKind::Sphere:
    case ShapeKind::None: break;
    }
    return Vec3::Zero();
}

struct Placed {
    const Shape* shape;
    Mat3 R;
    Vec3 t;
    Vec3 support(const Vec3& d) const { return R * coreSupportLocal(*shape, R.transpose() * d) + t; }
};

struct Vertex {
    Vec3 w, a, b;  // w = a - b
};

// The closest point to the origin of the convex hull of up to four vertices: every subset
// whose affine closest point lies inside it is a candidate; the nearest candidate is the
// answer. `inside` is set when the origin lies in a full tetrahedron.
void closestOnSimplex(std::vector<Vertex>& simplex, Vec3& v, Vec3& pa, Vec3& pb, bool& inside)
{
    const int n = static_cast<int>(simplex.size());
    double best = std::numeric_limits<double>::infinity();
    std::vector<Vertex> bestSet;
    std::vector<double> bestWeights;
    inside = false;
    for (int mask = 1; mask < (1 << n); ++mask) {
        std::vector<int> idx;
        for (int i = 0; i < n; ++i)
            if (mask & (1 << i))
                idx.push_back(i);
        const int k = static_cast<int>(idx.size());
        std::vector<double> weights(k, 0.0);
        Vec3 point;
        if (k == 1) {
            weights[0] = 1.0;
            point = simplex[idx[0]].w;
        } else {
            const Vec3 p0 = simplex[idx[0]].w;
            Eigen::MatrixXd E(3, k - 1);
            for (int i = 1; i < k; ++i)
                E.col(i - 1) = simplex[idx[i]].w - p0;
            const Eigen::MatrixXd G = E.transpose() * E;
            Eigen::FullPivLU<Eigen::MatrixXd> lu(G);
            lu.setThreshold(1e-12);
            if (lu.rank() < k - 1)
                continue;
            const Eigen::VectorXd mu = lu.solve(-E.transpose() * p0);
            double sum = 0;
            bool ok = true;
            for (int i = 1; i < k; ++i) {
                weights[i] = mu(i - 1);
                sum += mu(i - 1);
                if (mu(i - 1) < -1e-12)
                    ok = false;
            }
            weights[0] = 1.0 - sum;
            if (weights[0] < -1e-12 || !ok)
                continue;
            point = p0 + E * mu;
        }
        const double dist = point.squaredNorm();
        if (dist < best - 1e-30) {
            best = dist;
            bestSet.clear();
            for (int i : idx)
                bestSet.push_back(simplex[i]);
            bestWeights = weights;
            v = point;
            if (k == 4)
                inside = true;
        }
    }
    if (bestSet.empty()) {  // numerically degenerate: keep the nearest vertex
        auto it = std::min_element(simplex.begin(), simplex.end(), [](const Vertex& x, const Vertex& y) { return x.w.squaredNorm() < y.w.squaredNorm(); });
        bestSet = {*it};
        bestWeights = {1.0};
        v = it->w;
    }
    if (bestSet.size() < 4)
        inside = false;
    pa = Vec3::Zero();
    pb = Vec3::Zero();
    for (std::size_t i = 0; i < bestSet.size(); ++i) {
        pa += bestWeights[i] * bestSet[i].a;
        pb += bestWeights[i] * bestSet[i].b;
    }
    simplex = bestSet;
}

std::string pairKey(const std::string& a, const std::string& b) { return a < b ? a + "|" + b : b + "|" + a; }

std::string number(double value)
{
    std::ostringstream out;
    out.precision(6);
    out << value;
    return out.str();
}

}  // namespace

ShapeDistance shapeDistance(const Shape& a, const Mat4& poseA, const Shape& b, const Mat4& poseB)
{
    ShapeDistance out;
    const Placed A{&a, poseA.topLeftCorner<3, 3>(), poseA.topRightCorner<3, 1>()};
    const Placed B{&b, poseB.topLeftCorner<3, 3>(), poseB.topRightCorner<3, 1>()};
    const double mA = margin(a), mB = margin(b);
    const double scale = std::max({1e-9, shapeRadius(a), shapeRadius(b), (A.t - B.t).norm()});

    std::vector<Vertex> simplex;
    Vec3 dir = A.t - B.t;
    if (dir.squaredNorm() < 1e-30)
        dir = Vec3::UnitX();
    Vertex first{A.support(-dir) - B.support(dir), A.support(-dir), B.support(dir)};
    simplex.push_back(first);
    Vec3 v = first.w, pa = first.a, pb = first.b;
    bool inside = false;
    for (int it = 0; it < 128; ++it) {
        out.iterations = it + 1;
        if (v.norm() <= 1e-12 * scale) {
            inside = true;
            break;
        }
        const Vertex w{A.support(-v) - B.support(v), A.support(-v), B.support(v)};
        // Converged: the new support point brings the bound no closer than a relative 1e-12.
        if (v.squaredNorm() - v.dot(w.w) <= 1e-12 * v.squaredNorm())
            break;
        bool repeated = false;
        for (const Vertex& s : simplex)
            if ((s.w - w.w).squaredNorm() <= 1e-24 * scale * scale)
                repeated = true;
        if (repeated)
            break;
        simplex.push_back(w);
        closestOnSimplex(simplex, v, pa, pb, inside);
        if (inside)
            break;
    }
    const double core = inside ? 0.0 : v.norm();
    if (inside || core <= mA + mB + 1e-15 * scale) {
        out.intersecting = true;
        out.distance = 0.0;
        return out;
    }
    const Vec3 n = v / core;  // from B's core to A's core
    out.pointA = pa - mA * n;
    out.pointB = pb + mB * n;
    out.distance = core - mA - mB;
    return out;
}

void shapeBounds(const Shape& shape, const Mat4& pose, Vec3& lower, Vec3& upper)
{
    const Placed P{&shape, pose.topLeftCorner<3, 3>(), pose.topRightCorner<3, 1>()};
    const double m = margin(shape);
    for (int axis = 0; axis < 3; ++axis) {
        Vec3 e = Vec3::Zero();
        e(axis) = 1.0;
        upper(axis) = P.support(e)(axis) + m;
        lower(axis) = P.support(-e)(axis) - m;
    }
}

double shapeRadius(const Shape& s)
{
    switch (s.kind) {
    case ShapeKind::Box: return s.halfExtents.norm();
    case ShapeKind::Sphere: return s.radius;
    case ShapeKind::Capsule: return s.length / 2 + s.radius;
    case ShapeKind::Cylinder: return std::hypot(s.length / 2, s.radius);
    case ShapeKind::None: break;
    }
    return 0.0;
}

std::string InterferenceReport::summary() const
{
    std::string text;
    auto add = [&](const std::string& s) { text += (text.empty() ? "" : "; ") + s; };
    for (const Contact& c : intersections)
        add(c.a + " intersects " + c.b);
    for (const Contact& c : tooClose)
        add(c.a + " and " + c.b + " are " + number(c.distance) + " m apart (closer than the clearance)");
    for (const std::string& c : outside)
        add(c + " is outside the envelope");
    return text;
}

std::vector<std::pair<std::string, std::string>> checkedPairs(const Structure& s)
{
    std::set<std::string> excluded;
    for (const Joint& j : s.joints)
        excluded.insert(pairKey(j.parent, j.child));
    for (const ContactAllowance& a : s.allowances)
        excluded.insert(pairKey(a.a, a.b));
    std::vector<std::pair<std::string, std::string>> pairs;
    for (std::size_t i = 0; i < s.components.size(); ++i) {
        if (s.components[i].shape.kind == ShapeKind::None)
            continue;
        for (std::size_t k = i + 1; k < s.components.size(); ++k) {
            if (s.components[k].shape.kind == ShapeKind::None)
                continue;
            if (!excluded.count(pairKey(s.components[i].id, s.components[k].id)))
                pairs.emplace_back(s.components[i].id, s.components[k].id);
        }
    }
    return pairs;
}

namespace {

InterferenceReport interferenceAt(const Structure& s, const std::map<std::string, Mat4>& poses,
                                  const std::vector<std::pair<std::string, std::string>>& pairs, const InterferenceSettings& settings)
{
    InterferenceReport report;
    for (const auto& [a, b] : pairs) {
        const ShapeDistance d = shapeDistance(s.component(a)->shape, poses.at(a), s.component(b)->shape, poses.at(b));
        report.minimumDistance[pairKey(a, b)] = d.distance;
        if (d.intersecting)
            report.intersections.push_back({a, b, 0.0, true});
        else if (d.distance < settings.clearance)
            report.tooClose.push_back({a, b, d.distance, false});
    }
    if (s.envelope) {
        for (const Component& c : s.components) {
            if (c.shape.kind == ShapeKind::None)
                continue;
            Vec3 lo, hi;
            shapeBounds(c.shape, poses.at(c.id), lo, hi);
            if ((lo.array() < s.envelope->lower.array()).any() || (hi.array() > s.envelope->upper.array()).any())
                report.outside.push_back(c.id);
        }
    }
    return report;
}

// The margin of a component inside the envelope (negative when outside).
double envelopeMargin(const Structure& s, const Component& c, const Mat4& pose)
{
    Vec3 lo, hi;
    shapeBounds(c.shape, pose, lo, hi);
    return std::min((lo - s.envelope->lower).minCoeff(), (s.envelope->upper - hi).minCoeff());
}

// An upper bound, over every configuration, on the distance from joint j's origin to any point
// of component c carried by it: the lengths of the chain between them plus c's radius.
double leverBound(const Structure& s, const Joint& j, const std::string& componentId)
{
    // Walk up from the component to the joint, summing the offsets.
    double length = shapeRadius(s.component(componentId)->shape) + s.component(componentId)->frame.position.norm();
    std::string at = componentId;
    for (std::size_t guard = 0; guard <= s.joints.size(); ++guard) {
        const Joint* k = s.parentJoint(at);
        if (!k || k->id == j.id)
            break;
        if (k->kind == JointKind::Prismatic)
            length += std::max(std::abs(k->lower), std::abs(k->upper)) * k->axis.normalized().norm();
        length += k->anchor.position.norm();
        at = k->parent;
        if (at == kGround)
            break;
        length += s.component(at)->frame.position.norm();
    }
    return length;
}

}  // namespace

Result<InterferenceReport> interference(const Structure& structure, const ConfigurationState& state, const InterferenceSettings& settings)
{
    auto poses = worldPoses(structure, state);
    if (!poses)
        return Result<InterferenceReport>::failure(poses.message());
    return interferenceAt(structure, poses.value(), checkedPairs(structure), settings);
}

json PathCheck::toJson() const
{
    json v = json::array();
    for (const PathViolation& x : violations)
        v.push_back({{"s", x.s}, {"kind", x.kind}, {"items", x.items}, {"message", x.message}});
    return {{"valid", valid}, {"certified", certified}, {"method", method}, {"violations", v},
            {"minimumDistance", minimumDistance}, {"samples", samples}, {"limitations", limitations}};
}

PathCheck checkPath(const Structure& s, const std::vector<ConfigurationState>& waypoints, const InterferenceSettings& settings)
{
    PathCheck out;
    out.method = settings.continuous ? "continuous (conservative advancement)" : "discrete (samples only)";
    if (!settings.continuous)
        out.limitations.push_back("discrete check: only the samples are checked; a collision between samples can be missed");
    if (waypoints.empty()) {
        out.violations.push_back({0, "state", "", "a path needs at least one waypoint"});
        return out;
    }
    const bool loops = std::any_of(s.constraints.begin(), s.constraints.end(), [](const GeometricConstraint& c) { return c.kind != ConstraintKind::Contact; });
    if (loops && settings.continuous)
        out.limitations.push_back("closed loops: the passive joints are solved at the samples and assumed to move monotonically between them");
    const auto pairs = checkedPairs(s);
    for (const auto& [a, b] : pairs)
        out.minimumDistance[pairKey(a, b)] = std::numeric_limits<double>::infinity();
    bool certified = settings.continuous;

    struct Sample {
        double s;
        ConfigurationState state;
        std::map<std::string, Mat4> poses;
        bool ok = false;
    };
    // Places a state: closes its loops (from the guess) and computes the poses; records
    // state, closure and interference violations at the sample.
    auto place = [&](double at, ConfigurationState state) -> Sample {
        Sample sample{at, std::move(state), {}, false};
        ++out.samples;
        if (const ValidationReport r = validateState(s, sample.state); !r.valid()) {
            out.violations.push_back({at, "joint-limit", "", r.summary()});
            return sample;
        }
        if (loops) {
            auto closure = closeLoops(s, sample.state);
            if (!closure || !closure.value().closed) {
                out.violations.push_back({at, "closure", "", closure ? closure.value().message : closure.message()});
                return sample;
            }
            sample.state = closure.value().state;
            for (const std::string& c : closure.value().violatedContacts)
                out.violations.push_back({at, "closure", c, "a contact constraint is violated"});
        }
        auto poses = worldPoses(s, sample.state);
        if (!poses) {
            out.violations.push_back({at, "state", "", poses.message()});
            return sample;
        }
        sample.poses = poses.take();
        const InterferenceReport report = interferenceAt(s, sample.poses, pairs, settings);
        for (const Contact& c : report.intersections)
            out.violations.push_back({at, "intersection", c.a + "|" + c.b, c.a + " intersects " + c.b});
        for (const Contact& c : report.tooClose)
            out.violations.push_back({at, "clearance", c.a + "|" + c.b, c.a + " and " + c.b + " are " + number(c.distance) + " m apart"});
        for (const std::string& c : report.outside)
            out.violations.push_back({at, "envelope", c, c + " is outside the envelope"});
        for (const auto& [key, d] : report.minimumDistance)
            out.minimumDistance[key] = std::min(out.minimumDistance[key], d);
        sample.ok = report.clear();
        return sample;
    };
    // The bound on the motion of a component between two samples.
    auto motion = [&](const std::string& id, const ConfigurationState& x, const ConfigurationState& y) {
        double bound = 0.0;
        std::string at = id;
        for (std::size_t guard = 0; guard <= s.joints.size() && at != kGround; ++guard) {
            const Joint* j = s.parentJoint(at);
            if (!j)
                break;
            if (j->kind != JointKind::Fixed) {
                const double dq = std::abs(y.joints.at(j->id) - x.joints.at(j->id));
                bound += dq * (j->kind == JointKind::Prismatic ? 1.0 : leverBound(s, *j, id));
            }
            at = j->parent;
        }
        return bound;
    };
    // Verifies the interval between two good samples, refining it where the bound does not
    // separate a pair; depth-limited.
    std::function<void(const Sample&, const Sample&, int)> verify = [&](const Sample& x, const Sample& y, int depth) {
        bool needsSplit = false;
        double largestMotion = 0;
        for (const auto& [a, b] : pairs) {
            const double ma = motion(a, x.state, y.state), mb = motion(b, x.state, y.state);
            largestMotion = std::max(largestMotion, ma + mb);
            const double da = shapeDistance(s.component(a)->shape, x.poses.at(a), s.component(b)->shape, x.poses.at(b)).distance;
            const double db = shapeDistance(s.component(a)->shape, y.poses.at(a), s.component(b)->shape, y.poses.at(b)).distance;
            if ((da + db - ma - mb) / 2 <= settings.clearance)
                needsSplit = true;
        }
        if (s.envelope) {
            for (const Component& c : s.components) {
                if (c.shape.kind == ShapeKind::None)
                    continue;
                const double m = motion(c.id, x.state, y.state);
                largestMotion = std::max(largestMotion, m);
                if ((envelopeMargin(s, c, x.poses.at(c.id)) + envelopeMargin(s, c, y.poses.at(c.id)) - m) / 2 <= 0)
                    needsSplit = true;
            }
        }
        if (!needsSplit)
            return;
        if (largestMotion <= settings.resolution || depth > 40) {
            out.violations.push_back({(x.s + y.s) / 2, "clearance", "",
                                      "between s = " + number(x.s) + " and " + number(y.s)
                                          + " a pair cannot be shown to stay apart by the clearance (within the resolution "
                                          + number(settings.resolution) + " m)"});
            return;
        }
        ConfigurationState mid = x.state;
        for (auto& [id, q] : mid.joints)
            q = 0.5 * (x.state.joints.at(id) + y.state.joints.at(id));
        const Sample m = place((x.s + y.s) / 2, mid);
        if (!m.ok) {
            certified = false;
            return;
        }
        verify(x, m, depth + 1);
        verify(m, y, depth + 1);
    };

    Sample previous = place(0.0, waypoints.front());
    if (!previous.ok)
        certified = false;
    const int n = std::max(1, settings.samplesPerSegment);
    for (std::size_t k = 0; k + 1 < waypoints.size(); ++k) {
        const ConfigurationState& from = waypoints[k];
        const ConfigurationState& to = waypoints[k + 1];
        for (int i = 1; i <= n; ++i) {
            const double f = static_cast<double>(i) / n;
            ConfigurationState st = to;
            for (auto& [id, q] : st.joints) {
                const Joint* j = s.joint(id);
                const bool driven = j && !j->mechanism.empty();
                if (loops && !driven)
                    q = previous.state.joints.at(id);  // passive in a loop: continued from the last sample
                else if (i < n)
                    q = (1 - f) * from.joints.at(id) + f * to.joints.at(id);
            }
            Sample next = place(static_cast<double>(k) + f, st);
            // A loop followed continuously must arrive in the waypoint's own assembly mode.
            if (i == n && loops && next.ok)
                for (const auto& [id, q] : to.joints)
                    if (std::abs(next.state.joints.at(id) - q) > 1e-6) {
                        out.violations.push_back({static_cast<double>(k + 1), "closure", id,
                                                  "the loop followed from the previous waypoint arrives with " + id + " = "
                                                      + number(next.state.joints.at(id)) + ", the waypoint has " + number(q)
                                                      + " (another assembly mode: not reachable without disassembly)"});
                        next.ok = false;
                    }
            if (settings.continuous && previous.ok && next.ok)
                verify(previous, next, 0);
            else if (!next.ok)
                certified = false;
            previous = std::move(next);
        }
    }
    std::sort(out.violations.begin(), out.violations.end(), [](const PathViolation& a, const PathViolation& b) { return a.s < b.s; });
    out.valid = out.violations.empty();
    out.certified = out.valid && certified;
    return out;
}

}  // namespace resonant::programmable
