#include "coupling/ProgrammableTransitions.h"

#include "control/Actuators.h"
#include "coupling/ProgrammableNetworks.h"
#include "oscillators/LumpedNetwork.h"
#include "programmable/Actuation.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/LoopClosure.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>

namespace resonant::coupling {

using namespace programmable;
using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(4);
    out << value;
    return out.str();
}

const ConnectionState* stateOf(const Connection& c, const ConfigurationState& st)
{
    auto it = st.connections.find(c.id);
    const std::string name = it != st.connections.end() ? it->second : c.states.front().name;
    for (const ConnectionState& x : c.states)
        if (x.name == name)
            return &x;
    return nullptr;
}

// The mechanics of one state: poses, joint frames, mass matrix, potential and connection gaps.
struct Mechanics {
    const Structure& s;
    std::vector<const Joint*> joints;  // the movable joints, the coordinates' order
    std::map<std::string, int> index;
    Vec3 gravity;
    ConfigurationState moving;  // connection states for the compliant elements

    struct Placed {
        std::map<std::string, Mat4> poses;
        std::map<std::string, Mat4> frames;
    };

    Result<Placed> place(const Eigen::VectorXd& q) const
    {
        ConfigurationState st = moving;
        for (std::size_t i = 0; i < joints.size(); ++i)
            st.joints[joints[i]->id] = q(static_cast<Eigen::Index>(i));
        auto poses = placeComponents(s, st);
        if (!poses)
            return Result<Placed>::failure(poses.message());
        Placed p{poses.take(), {}};
        for (const Joint* j : joints)
            p.frames[j->id] = (j->parent == kGround ? Mat4::Identity() : p.poses.at(j->parent)) * j->anchor.matrix();
        return p;
    }

    Eigen::MatrixXd massMatrix(const Placed& p) const
    {
        const int n = static_cast<int>(joints.size());
        Eigen::MatrixXd M = Eigen::MatrixXd::Zero(n, n);
        for (const Component& c : s.components) {
            if (!(c.mass.mass > 0) && c.mass.inertia.isZero())
                continue;
            const Mat4& pose = p.poses.at(c.id);
            const Mat3 R = pose.topLeftCorner<3, 3>();
            const Vec3 pc = R * c.mass.centre + pose.topRightCorner<3, 1>();
            Eigen::MatrixXd Jv = Eigen::MatrixXd::Zero(3, n), Jw = Eigen::MatrixXd::Zero(3, n);
            std::string at = c.id;
            for (std::size_t guard = 0; guard <= s.joints.size() && at != kGround; ++guard) {
                const Joint* j = s.parentJoint(at);
                if (!j)
                    break;
                if (j->kind != JointKind::Fixed) {
                    const int k = index.at(j->id);
                    const Mat4& f = p.frames.at(j->id);
                    const Vec3 a = (f.topLeftCorner<3, 3>() * j->axis).normalized();
                    if (j->kind == JointKind::Revolute) {
                        Jv.col(k) = a.cross(pc - f.topRightCorner<3, 1>());
                        Jw.col(k) = a;
                    } else {
                        Jv.col(k) = a;
                    }
                }
                at = j->parent;
            }
            const Mat3 I = R * c.mass.inertia * R.transpose();
            M += c.mass.mass * Jv.transpose() * Jv + Jw.transpose() * I * Jw;
        }
        return M;
    }

    double gap(const Placed& p, const Connection& c) const
    {
        auto world = [&](const std::string& id, const Vec3& local) -> Vec3 {
            if (id == kGround)
                return local;
            const Mat4& m = p.poses.at(id);
            return m.topLeftCorner<3, 3>() * local + m.topRightCorner<3, 1>();
        };
        return (world(c.a, c.pointA) - world(c.b, c.pointB)).norm();
    }

    double gravityPotential(const Placed& p) const
    {
        double v = 0.0;
        for (const Component& c : s.components) {
            const Mat4& pose = p.poses.at(c.id);
            const Vec3 pc = pose.topLeftCorner<3, 3>() * c.mass.centre + pose.topRightCorner<3, 1>();
            v -= c.mass.mass * gravity.dot(pc);
        }
        return v;
    }

    double elasticPotential(const Placed& p) const
    {
        double v = 0.0;
        for (const Connection& c : s.connections) {
            const ConnectionState* st = stateOf(c, moving);
            const double x = gap(p, c) - c.restLength;
            if (st->engagement == Engagement::Compliant || (st->engagement == Engagement::Contact && st->stiffness > 0 && x < 0))
                v += 0.5 * st->stiffness * x * x;
        }
        return v;
    }
};

Eigen::VectorXd difference(const std::vector<Eigen::VectorXd>& x, std::size_t k, double dt)
{
    return (x[k + 1] - x[k - 1]) / (2 * dt);
}

}  // namespace

json TransitionResult::toJson(bool histories) const
{
    json actuatorsJson = json::array();
    for (const ActuatorHistory& a : actuators) {
        json j{{"mechanism", a.mechanism}, {"joint", a.joint}, {"forceUnit", a.forceUnit}, {"motionUnit", a.motionUnit},
               {"peakForce", a.peakForce}, {"rmsForce", a.rmsForce}, {"peakSpeed", a.peakSpeed},
               {"peakAcceleration", a.peakAcceleration}, {"peakPower", a.peakPower}, {"work", a.work},
               {"positiveWork", a.positiveWork}, {"negativeWork", a.negativeWork}, {"electricalEnergy", a.electricalEnergy},
               {"recovered", a.recovered}, {"holdingEnergy", a.holdingEnergy}, {"driveLoss", a.driveLoss}, {"exceeded", a.exceeded}};
        if (histories)
            j.update({{"position", a.position}, {"velocity", a.velocity}, {"force", a.force}, {"power", a.power},
                      {"electricalPower", a.electricalPower}});
        actuatorsJson.push_back(std::move(j));
    }
    json switchesJson = json::array();
    for (const SwitchRecord& r : switches)
        switchesJson.push_back({{"connection", r.connection}, {"from", r.from}, {"to", r.to}, {"time", r.time},
                                {"extension", r.extension}, {"relativeVelocity", r.relativeVelocity},
                                {"impactLoss", r.effect.impactLoss}, {"released", r.effect.released},
                                {"supplied", r.effect.supplied}, {"impulse", r.effect.impulse}, {"handling", r.effect.handling}});
    json out{{"plan", plan.toJson()},
             {"fidelity", fidelity},
             {"feasible", feasible},
             {"reasons", reasons},
             {"limitations", limitations},
             {"completionTime", std::isfinite(completionTime) ? json(completionTime) : json()},
             {"actuators", actuatorsJson},
             {"energy",
              {{"actuatorWork", energy.actuatorWork},
               {"kineticChange", energy.kineticChange},
               {"gravityChange", energy.gravityChange},
               {"elasticChange", energy.elasticChange},
               {"frictionLoss", energy.frictionLoss},
               {"dampingLoss", energy.dampingLoss},
               {"residual", energy.residual},
               {"electricalInput", energy.electricalInput},
               {"recovered", energy.recovered},
               {"driveLoss", energy.driveLoss},
               {"switchingEnergy", energy.switchingEnergy},
               {"impactLoss", energy.impactLoss}}},
             {"switches", switchesJson},
             {"path", path.toJson()},
             {"mount",
              {{"computed", mount.computed}, {"base", mount.base}, {"note", mount.note},
               {"peakDisplacement", mount.peakDisplacement}, {"residualEnergy", mount.residualEnergy}}}};
    if (histories)
        out["time"] = time;
    return out;
}

Result<TransitionResult> simulateTransition(const Structure& s, const TransitionPlan& plan, const TransitionSettings& settings)
{
    using R = Result<TransitionResult>;
    if (!(settings.dt > 0))
        return R::failure("the time step must be positive");
    TransitionResult out;
    out.plan = plan;
    out.fidelity = "dynamic (rigid bodies)";
    out.limitations.push_back("rigid components: their deformation during the transition is not modelled");
    for (const std::string& i : plan.idealizations)
        out.limitations.push_back(i);

    Mechanics mech{s, {}, {}, settings.gravity, plan.moving};
    for (const Joint& j : s.joints)
        if (j.kind != JointKind::Fixed) {
            mech.index[j.id] = static_cast<int>(mech.joints.size());
            mech.joints.push_back(&j);
        }
    const int n = static_cast<int>(mech.joints.size());
    const bool loops = std::any_of(s.constraints.begin(), s.constraints.end(), [](const GeometricConstraint& c) { return c.kind != ConstraintKind::Contact; });

    // The drives: a command model per actuated motion, the plan's profile for a manual one.
    struct Drive {
        const JointMotion* motion;
        std::optional<ActuatorCharacteristic> actuator;
        std::optional<control::Actuator> command;
    };
    std::vector<Drive> drives;
    for (const JointMotion& m : plan.motions) {
        Drive d{&m, std::nullopt, std::nullopt};
        const Mechanism* mechanism = s.mechanism(m.mechanism);
        if (mechanism && mechanism->kind == MechanismKind::Actuator) {
            auto a = actuatorCharacteristic(*mechanism);
            if (!a)
                return R::failure(a.message());
            d.actuator = a.value();
            auto act = control::Actuator::create(commandModel(a.value(), *s.joint(m.joint), m.from));
            if (!act)
                return R::failure(act.message());
            d.command = act.take();
        } else {
            out.fidelity = "kinematic (a manual motion: no forces or energy for it)";
        }
        drives.push_back(std::move(d));
    }
    // Driven joints that do not move in this transition still hold their coordinate.
    std::set<std::string> drivenJoints;
    for (const Joint* j : mech.joints)
        if (!j->mechanism.empty())
            drivenJoints.insert(j->id);

    // The sampled motion: two samples of rest before the motion, then until settled.
    const double t0 = plan.motionStart - 2 * settings.dt;
    const double tMax = plan.motionEnd + settings.settleTimeout;
    std::vector<double> times;
    std::vector<Eigen::VectorXd> q;
    std::vector<std::vector<double>> commands(drives.size());
    ConfigurationState last = plan.at(plan.motionStart);
    if (loops) {
        auto c = closeLoops(s, last);
        if (!c || !c.value().closed)
            return R::failure("the start state's loops do not close: " + (c ? c.value().message : c.message()));
        last = c.value().state;
    }
    int settledAt = -1;
    for (int k = 0;; ++k) {
        const double t = t0 + k * settings.dt;
        ConfigurationState st = plan.at(std::max(t, plan.motionStart));
        for (std::size_t d = 0; d < drives.size(); ++d) {
            const double cmd = drives[d].motion->at(t);
            commands[d].push_back(cmd);
            if (drives[d].command) {
                if (k > 0)
                    drives[d].command->step(cmd, settings.dt);
                st.joints[drives[d].motion->joint] = drives[d].command->output();
            }
        }
        // Passive joints: closed from the last sample (loops), else held where they started.
        for (const Joint* j : mech.joints)
            if (j->mechanism.empty())
                st.joints[j->id] = last.joints.at(j->id);
        if (loops) {
            auto c = closeLoops(s, st);
            if (!c || !c.value().closed) {
                out.reasons.push_back("at t = " + number(t) + " s the loops do not close: " + (c ? c.value().message : c.message()));
                break;
            }
            st = c.value().state;
        }
        Eigen::VectorXd x(n);
        for (int i = 0; i < n; ++i)
            x(i) = st.joints.at(mech.joints[i]->id);
        times.push_back(t);
        q.push_back(x);
        out.states.push_back(st);
        last = st;
        if (settledAt < 0 && t >= plan.motionEnd && q.size() >= 3) {
            bool settled = true;
            for (const Drive& d : drives) {
                const int i = mech.index.at(d.motion->joint);
                const double speed = (q[q.size() - 1](i) - q[q.size() - 3](i)) / (2 * settings.dt);
                if (std::abs(q.back()(i) - d.motion->to) > settings.settleTolerance || std::abs(speed) > settings.settleSpeed)
                    settled = false;
            }
            if (settled) {
                settledAt = k;
                out.completionTime = t;
            }
        }
        if (settledAt >= 0 && k >= settledAt + 2)
            break;
        if (t > tMax) {
            out.reasons.push_back("the actuators did not bring the joints to the target within " + number(settings.settleTimeout)
                                  + " s of the planned motion's end");
            break;
        }
    }
    if (drives.empty()) {  // nothing moves: the transition is its switching only
        out.completionTime = plan.motionEnd;
    }
    out.time = times;
    const std::size_t K = q.size();

    // The derivatives and the generalized forces at the interior samples.
    std::vector<Eigen::VectorXd> qd(K, Eigen::VectorXd::Zero(n)), qdd(K, Eigen::VectorXd::Zero(n));
    for (std::size_t k = 1; k + 1 < K; ++k)
        qd[k] = difference(q, k, settings.dt);
    for (std::size_t k = 2; k + 2 < K; ++k)
        qdd[k] = difference(qd, k, settings.dt);
    std::vector<double> kinetic(K, 0.0), gravityV(K, 0.0), elasticV(K, 0.0);
    std::vector<Eigen::VectorXd> momentum(K, Eigen::VectorXd::Zero(n)), Q(K, Eigen::VectorXd::Zero(n));
    std::vector<double> frictionPower(K, 0.0), dampingPower(K, 0.0);
    std::vector<Eigen::MatrixXd> S(K);
    std::vector<int> drivenIndex;
    for (const Joint* j : mech.joints)
        if (drivenJoints.count(j->id))
            drivenIndex.push_back(mech.index.at(j->id));
    const int nd = static_cast<int>(drivenIndex.size());
    const double h = 1e-6;
    for (std::size_t k = 0; k < K; ++k) {
        auto p = mech.place(q[k]);
        if (!p)
            return R::failure(p.message());
        const Eigen::MatrixXd M = mech.massMatrix(p.value());
        momentum[k] = M * qd[k];
        kinetic[k] = 0.5 * qd[k].dot(momentum[k]);
        gravityV[k] = mech.gravityPotential(p.value());
        elasticV[k] = mech.elasticPotential(p.value());
        // dT/dq and dV/dq by central differences; the damping of compliant connections.
        Eigen::VectorXd dT(n), dV(n), damping = Eigen::VectorXd::Zero(n);
        for (int i = 0; i < n; ++i) {
            Eigen::VectorXd xp = q[k], xm = q[k];
            xp(i) += h;
            xm(i) -= h;
            auto pp = mech.place(xp), pm = mech.place(xm);
            if (!pp || !pm)
                return R::failure("the structure cannot be placed near sample " + std::to_string(k));
            dT(i) = (0.5 * qd[k].dot(mech.massMatrix(pp.value()) * qd[k]) - 0.5 * qd[k].dot(mech.massMatrix(pm.value()) * qd[k])) / (2 * h);
            dV(i) = (mech.gravityPotential(pp.value()) + mech.elasticPotential(pp.value()) - mech.gravityPotential(pm.value())
                     - mech.elasticPotential(pm.value()))
                    / (2 * h);
        }
        for (const Connection& c : s.connections) {
            const ConnectionState* st = stateOf(c, plan.moving);
            if (st->engagement != Engagement::Compliant || !(st->damping > 0))
                continue;
            Eigen::VectorXd grad(n);
            for (int i = 0; i < n; ++i) {
                Eigen::VectorXd xp = q[k], xm = q[k];
                xp(i) += h;
                xm(i) -= h;
                grad(i) = (mech.gap(mech.place(xp).value(), c) - mech.gap(mech.place(xm).value(), c)) / (2 * h);
            }
            const double rate = grad.dot(qd[k]);
            damping += st->damping * rate * grad;
            dampingPower[k] += st->damping * rate * rate;
        }
        Eigen::VectorXd friction = Eigen::VectorXd::Zero(n);
        for (int i = 0; i < n; ++i) {
            const Joint* j = mech.joints[i];
            friction(i) = j->friction * std::tanh(qd[k](i) / 1e-6) + j->damping * qd[k](i);
            frictionPower[k] += friction(i) * qd[k](i);
        }
        Q[k] = -dT + dV + friction + damping;  // the d/dt(M qdot) term is added below
        // The projection onto the driven joints: identity for open chains; through the
        // closure equations' Jacobian for closed loops.
        Eigen::MatrixXd Sk = Eigen::MatrixXd::Zero(n, nd);
        for (int d = 0; d < nd; ++d)
            Sk(drivenIndex[d], d) = 1.0;
        if (loops) {
            ConfigurationState st = out.states[k];
            auto phi0 = closureEquations(s, st);
            if (!phi0)
                return R::failure(phi0.message());
            Eigen::MatrixXd J(phi0.value().size(), n);
            for (int i = 0; i < n; ++i) {
                ConfigurationState sp = st, sm = st;
                sp.joints[mech.joints[i]->id] += h;
                sm.joints[mech.joints[i]->id] -= h;
                J.col(i) = (closureEquations(s, sp).value() - closureEquations(s, sm).value()) / (2 * h);
            }
            std::vector<int> passive;
            for (int i = 0; i < n; ++i)
                if (!drivenJoints.count(mech.joints[i]->id) && J.col(i).norm() > 1e-12)
                    passive.push_back(i);
            if (!passive.empty()) {
                Eigen::MatrixXd Jp(J.rows(), passive.size()), Jd(J.rows(), nd);
                for (std::size_t i = 0; i < passive.size(); ++i)
                    Jp.col(i) = J.col(passive[i]);
                for (int d = 0; d < nd; ++d)
                    Jd.col(d) = J.col(drivenIndex[d]);
                const Eigen::MatrixXd follow = -Jp.completeOrthogonalDecomposition().solve(Jd);
                for (std::size_t i = 0; i < passive.size(); ++i)
                    Sk.row(passive[i]) = follow.row(i);
            }
        }
        S[k] = Sk;
    }
    for (std::size_t k = 1; k + 1 < K; ++k)
        Q[k] += (momentum[k + 1] - momentum[k - 1]) / (2 * settings.dt);

    // Passive joints that no loop moves must be held by their friction.
    for (int i = 0; i < n; ++i) {
        const Joint* j = mech.joints[i];
        if (drivenJoints.count(j->id))
            continue;
        bool constrained = false;
        for (std::size_t k = 0; k < K && !constrained; ++k)
            for (int d = 0; d < nd; ++d)
                constrained = constrained || std::abs(S[k](i, d)) > 1e-12;
        if (constrained)
            continue;
        double needed = 0.0;
        for (std::size_t k = 1; k + 1 < K; ++k)
            needed = std::max(needed, std::abs(Q[k](i) - j->friction * std::tanh(qd[k](i) / 1e-6)));
        if (needed > j->friction)
            out.reasons.push_back("passive joint " + j->id + " is not held: the transition pushes it with up to " + number(needed)
                                  + (j->kind == JointKind::Revolute ? " N m" : " N") + ", its friction holds " + number(j->friction)
                                  + " (a free joint would move: forward dynamics is not modelled)");
        if (std::abs(plan.target.joints.at(j->id) - plan.start.joints.at(j->id)) > 1e-12)
            out.reasons.push_back("passive joint " + j->id + " changes, and nothing moves it");
    }

    // The actuators.
    double holdingTime = std::isfinite(out.completionTime) ? out.completionTime - plan.motionStart : plan.motionEnd - plan.motionStart;
    std::map<std::string, std::vector<double>> forceOfJoint;
    for (std::size_t d = 0; d < drives.size(); ++d) {
        const Drive& drive = drives[d];
        ActuatorHistory a;
        a.mechanism = drive.motion->mechanism;
        a.joint = drive.motion->joint;
        const int i = mech.index.at(a.joint);
        const int column = static_cast<int>(std::find(drivenIndex.begin(), drivenIndex.end(), i) - drivenIndex.begin());
        a.motionUnit = s.joint(a.joint)->kind == JointKind::Revolute ? "rad" : "m";
        a.forceUnit = s.joint(a.joint)->kind == JointKind::Revolute ? "N m" : "N";
        a.command = commands[d];
        double sumSquares = 0.0;
        for (std::size_t k = 0; k < K; ++k) {
            const double tau = (k >= 1 && k + 1 < K) ? S[k].col(column).dot(Q[k]) : 0.0;
            const double v = qd[k](i), acc = qdd[k](i);
            const double power = tau * v;
            a.position.push_back(q[k](i));
            a.velocity.push_back(v);
            a.acceleration.push_back(acc);
            a.force.push_back(tau);
            a.power.push_back(power);
            double electrical = 0.0;
            if (drive.actuator) {
                electrical = power > 0 ? power / drive.actuator->efficiency : power * drive.actuator->regeneration;
                if (times[k] >= plan.motionStart && times[k] <= plan.motionStart + holdingTime)
                    electrical += drive.actuator->holdingPower;
            }
            a.electricalPower.push_back(electrical);
            a.peakForce = std::max(a.peakForce, std::abs(tau));
            a.peakSpeed = std::max(a.peakSpeed, std::abs(v));
            a.peakAcceleration = std::max(a.peakAcceleration, std::abs(acc));
            a.peakPower = std::max(a.peakPower, std::abs(power));
            if (k >= 1 && k + 1 < K)
                sumSquares += tau * tau;
        }
        // Trapezoidal sums over the interior samples.
        for (std::size_t k = 1; k + 2 < K; ++k) {
            const double w = 0.5 * (a.power[k] + a.power[k + 1]) * settings.dt;
            a.work += w;
            (w > 0 ? a.positiveWork : a.negativeWork) += w;
            if (drive.actuator) {
                const double p0 = a.power[k], p1 = a.power[k + 1];
                const double motoring = 0.5 * (std::max(p0, 0.0) + std::max(p1, 0.0)) * settings.dt;
                const double braking = 0.5 * (std::max(-p0, 0.0) + std::max(-p1, 0.0)) * settings.dt;
                a.electricalEnergy += motoring / drive.actuator->efficiency;
                a.recovered += braking * drive.actuator->regeneration;
                a.driveLoss += motoring * (1 / drive.actuator->efficiency - 1) + braking * (1 - drive.actuator->regeneration);
            }
        }
        if (drive.actuator) {
            a.holdingEnergy = drive.actuator->holdingPower * holdingTime;
            a.electricalEnergy += a.holdingEnergy;
            a.driveLoss += a.holdingEnergy;
            const ActuatorCharacteristic& c = *drive.actuator;
            const double interior = K > 2 ? static_cast<double>(K - 2) : 1.0;
            a.rmsForce = std::sqrt(sumSquares / interior);
            if (a.peakForce > c.maxForce * (1 + 1e-9))
                a.exceeded.push_back("needs " + number(a.peakForce) + " " + a.forceUnit + ", the actuator gives " + number(c.maxForce));
            if (a.peakSpeed > c.maxSpeed * (1 + 1e-6))
                a.exceeded.push_back("needs a speed of " + number(a.peakSpeed) + ", the limit is " + number(c.maxSpeed));
            if (a.peakAcceleration > c.maxAcceleration * (1 + 1e-3))
                a.exceeded.push_back("needs an acceleration of " + number(a.peakAcceleration) + ", the limit is " + number(c.maxAcceleration));
            if (c.continuousForce > 0 && a.rmsForce > c.continuousForce)
                a.exceeded.push_back("its rms force " + number(a.rmsForce) + " exceeds the continuous (thermal) rating " + number(c.continuousForce));
            for (const std::string& e : a.exceeded)
                out.reasons.push_back(a.mechanism + " " + e);
        }
        forceOfJoint[a.joint] = a.force;
        out.energy.actuatorWork += a.work;
        out.energy.electricalInput += a.electricalEnergy;
        out.energy.recovered += a.recovered;
        out.energy.driveLoss += a.driveLoss;
        out.actuators.push_back(std::move(a));
    }
    if (K >= 4) {
        const std::size_t first = 1, lastK = K - 2;
        out.energy.kineticChange = kinetic[lastK] - kinetic[first];
        out.energy.gravityChange = gravityV[lastK] - gravityV[first];
        out.energy.elasticChange = elasticV[lastK] - elasticV[first];
        for (std::size_t k = first; k < lastK; ++k) {
            out.energy.frictionLoss += 0.5 * (frictionPower[k] + frictionPower[k + 1]) * settings.dt;
            out.energy.dampingLoss += 0.5 * (dampingPower[k] + dampingPower[k + 1]) * settings.dt;
        }
    }
    out.energy.residual = out.energy.actuatorWork
                          - (out.energy.kineticChange + out.energy.gravityChange + out.energy.elasticChange + out.energy.frictionLoss
                             + out.energy.dampingLoss);
    // A manual motion: its path is planned, its forces are not modelled - no force, work or
    // energy is claimed for the transition (its fidelity is kinematic).
    const bool kinematic = out.fidelity.rfind("kinematic", 0) == 0;
    if (kinematic) {
        for (ActuatorHistory& a : out.actuators) {
            for (std::vector<double>* v : {&a.force, &a.power, &a.electricalPower})
                std::fill(v->begin(), v->end(), 0.0);
            a.work = a.positiveWork = a.negativeWork = a.electricalEnergy = a.recovered = a.holdingEnergy = a.driveLoss = 0.0;
            a.peakForce = a.rmsForce = a.peakPower = 0.0;
            a.exceeded.clear();
        }
        for (auto& [joint, force] : forceOfJoint)
            std::fill(force.begin(), force.end(), 0.0);
        out.energy = TransitionEnergy{};
        out.limitations.push_back("a manual motion: its path is planned; its forces, work and energy are not modelled");
    }

    // Connections held rigid through the motion must not be strained by it.
    for (const Connection& c : s.connections) {
        const ConnectionState* st = stateOf(c, plan.moving);
        if (st->engagement != Engagement::Rigid && st->engagement != Engagement::Controlled && st->engagement != Engagement::Contact)
            continue;
        double worst = 0.0;
        for (std::size_t k = 0; k < K; ++k)
            worst = std::max(worst, std::abs(mech.gap(mech.place(q[k]).value(), c) - c.restLength));
        if (worst > 1e-6) {
            if (st->engagement == Engagement::Contact)
                out.limitations.push_back("contact " + c.id + " separates during the motion (by " + number(worst) + " m)");
            else
                out.reasons.push_back("the motion strains " + c.id + " (" + st->name + ") by " + number(worst)
                                      + " m: it must be released before the motion");
        }
    }

    // Switching: the plan's actions, the engagements once the target is reached.
    const double delay = std::isfinite(out.completionTime) ? std::max(0.0, out.completionTime - plan.motionEnd) : 0.0;
    auto record = [&](const SwitchAction& a, double when) {
        out.energy.switchingEnergy += a.energy;
        if (a.kind != "connection")
            return;
        const Connection* c = s.connection(a.item);
        SwitchRecord r;
        r.connection = c->id;
        r.from = a.from;
        r.to = a.to;
        r.time = when;
        // The state of the motion at that time (before the first or after the last sample: at rest).
        std::size_t k = 0;
        while (k + 1 < K && times[k] < when)
            ++k;
        k = std::clamp<std::size_t>(k, 1, K >= 2 ? K - 2 : 0);
        const auto p0 = mech.place(q[k - 1]), p1 = mech.place(q[std::min(k + 1, K - 1)]);
        const double g = mech.gap(mech.place(q[k]).value(), *c);
        r.extension = g - c->restLength;
        r.relativeVelocity = -(mech.gap(p1.value(), *c) - mech.gap(p0.value(), *c)) / (2 * settings.dt);
        const double ma = c->a == kGround ? std::numeric_limits<double>::infinity() : s.component(c->a)->mass.mass;
        const double mb = c->b == kGround ? std::numeric_limits<double>::infinity() : s.component(c->b)->mass.mass;
        r.reducedMass = std::isinf(ma) ? mb : (std::isinf(mb) ? ma : (ma + mb > 0 ? ma * mb / (ma + mb) : 0.0));
        const ConnectionState* from = nullptr;
        const ConnectionState* to = nullptr;
        for (const ConnectionState& x : c->states) {
            if (x.name == a.from)
                from = &x;
            if (x.name == a.to)
                to = &x;
        }
        r.effect = switchingEffect(*from, *to, r.extension, r.relativeVelocity, r.reducedMass);
        out.energy.impactLoss += r.effect.impactLoss;
        out.switches.push_back(std::move(r));
    };
    for (const SwitchAction& a : plan.releases)
        record(a, a.start);
    for (const SwitchAction& a : plan.engagements)
        record(a, a.start + delay);
    if (delay > 0 && !plan.engagements.empty())
        out.limitations.push_back("the engagements wait " + number(delay) + " s for the actuators to settle on the target");

    // The path the joints actually followed, checked for interference between its samples.
    std::vector<ConfigurationState> waypoints;
    const std::size_t stride = std::max<std::size_t>(1, K / std::max(1, settings.pathWaypoints));
    for (std::size_t k = 0; k < K; k += stride)
        waypoints.push_back(out.states[k]);
    if (K > 0 && (K - 1) % stride != 0)
        waypoints.push_back(out.states.back());
    out.path = checkPath(s, waypoints, settings.interference);
    out.limitations.push_back("interference is checked on the sampled motion, linear between " + std::to_string(waypoints.size())
                              + " of its states");
    for (const PathViolation& v : out.path.violations)
        out.reasons.push_back("path: " + v.message);

    // The base on compliant mounts, driven by the reactions of the linear drives.
    for (const ActuatorHistory& a : out.actuators) {
        const Joint* j = s.joint(a.joint);
        if (kinematic || j->kind != JointKind::Prismatic || j->parent == kGround || !s.mechanism(a.mechanism)
            || s.mechanism(a.mechanism)->kind != MechanismKind::Actuator)
            continue;
        auto p = mech.place(q.front());
        const Mat4& frame = p.value().frames.at(j->id);
        const Vec3 axis = (frame.topLeftCorner<3, 3>() * j->axis).normalized();
        ConfigurationState moving = out.states.front();
        moving.connections = plan.moving.connections;
        auto net = lumpedNetwork(s, moving, axis);
        if (!net) {
            out.mount.note = "no mount transient: " + net.message();
            break;
        }
        int base = -1;
        for (std::size_t c = 0; c < net.value().coordinates.size(); ++c)
            for (const std::string& id : net.value().coordinates[c])
                if (id == j->parent)
                    base = static_cast<int>(c);
        if (base < 0) {
            out.mount.note = "the drives' base " + j->parent + " is grounded rigidly: no mount transient";
            break;
        }
        const std::vector<double> force = a.force;
        const std::vector<double> sampleTimes = times;
        oscillators::TransientOptions options;
        options.duration = (times.back() - times.front()) + settings.mountWindow;
        options.dt = settings.dt / 4;
        options.samples = 400;
        const int coordinates = net.value().network.size();
        options.force = [&, base, coordinates](double t) {
            std::vector<double> f(coordinates, 0.0);
            const double at = t + sampleTimes.front();
            if (at <= sampleTimes.front() || at >= sampleTimes.back())
                return f;
            const auto it = std::upper_bound(sampleTimes.begin(), sampleTimes.end(), at);
            const std::size_t k = static_cast<std::size_t>(it - sampleTimes.begin());
            const double w = (at - sampleTimes[k - 1]) / (sampleTimes[k] - sampleTimes[k - 1]);
            f[base] = -((1 - w) * force[k - 1] + w * force[k]);  // the reaction on the base
            return f;
        };
        auto run = oscillators::integrate(net.value().network, options);
        if (!run) {
            out.mount.note = "no mount transient: " + run.message();
            break;
        }
        out.mount.computed = true;
        out.mount.base = net.value().network.names[base];
        out.mount.note = "staged approximation: the base is rigid in the transition's dynamics; its response to the drives' reaction "
                         "is computed afterwards on the lumped network (one-way)";
        out.mount.time = run.value().time;
        out.mount.displacement = run.value().displacement[base];
        for (double x : out.mount.displacement)
            out.mount.peakDisplacement = std::max(out.mount.peakDisplacement, std::abs(x));
        out.mount.residualEnergy = run.value().energy[base].back();
        out.limitations.push_back(out.mount.note);
        break;
    }

    out.feasible = out.reasons.empty() && std::isfinite(out.completionTime);
    return out;
}

Status performTransition(Structure& s, const TransitionResult& result, const std::string& cause)
{
    if (!result.feasible)
        return Status::failure("transition refused: it is not feasible: "
                               + (result.reasons.empty() ? std::string("it did not complete") : result.reasons.front()));
    const ConfigurationState& start = result.plan.start;
    for (const auto& [id, q] : start.joints)
        if (!s.current.joints.count(id) || std::abs(s.current.joints.at(id) - q) > 1e-9)
            return Status::failure("transition refused: the structure is not in the plan's start state (" + id + ")");
    if (s.current.connections != start.connections || s.current.materialStates != start.materialStates || s.current.stowed != start.stowed)
        return Status::failure("transition refused: the structure is not in the plan's start state");
    if (const ConfigurationCheck check = checkConfiguration(s, result.plan.target); !check.valid)
        return Status::failure("transition refused: the target is not a configuration: " + check.summary());
    TransitionRecord record;
    record.from = s.currentConfiguration;
    record.to = matchingConfiguration(s, result.plan.target).value_or("");
    record.fidelity = result.fidelity.rfind("dynamic", 0) == 0 ? TransitionFidelity::Dynamic : TransitionFidelity::Kinematic;
    record.cause = cause;
    record.structureRevision = s.revision;
    record.details = {{"duration", result.plan.duration},
                      {"completionTime", result.completionTime},
                      {"actuatorWork", result.energy.actuatorWork},
                      {"electricalInput", result.energy.electricalInput},
                      {"recovered", result.energy.recovered},
                      {"switchingEnergy", result.energy.switchingEnergy},
                      {"geometryFrom", geometryRevision(s, s.current)},
                      {"geometryTo", geometryRevision(s, result.plan.target)},
                      {"topologyFrom", topologyRevision(s, s.current)},
                      {"topologyTo", topologyRevision(s, result.plan.target)},
                      {"limitations", result.limitations}};
    s.transitions.push_back(std::move(record));
    s.current = result.plan.target;
    s.currentConfiguration = s.transitions.back().to;
    return Status::success();
}

}  // namespace resonant::coupling
