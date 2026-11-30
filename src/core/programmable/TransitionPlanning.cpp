#include "programmable/TransitionPlanning.h"

#include "programmable/StructureDesign.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::programmable {

using nlohmann::json;

namespace {

int rank(Engagement e)
{
    switch (e) {
    case Engagement::Disconnected: return 0;
    case Engagement::Contact: return 1;
    case Engagement::Compliant: return 2;
    case Engagement::Controlled: return 3;
    case Engagement::Rigid: return 4;
    }
    return 0;
}

const ConnectionState* stateNamed(const Connection& c, const std::string& name)
{
    for (const ConnectionState& s : c.states)
        if (s.name == name)
            return &s;
    return nullptr;
}

std::string connectionState(const Connection& c, const ConfigurationState& st)
{
    auto it = st.connections.find(c.id);
    return it != st.connections.end() ? it->second : c.states.front().name;
}

// The stated switching time and energy of a mechanism; idealized when it is not an actuator or
// states no switching time.
SwitchAction switchOf(const Structure& s, const std::string& mechanism)
{
    SwitchAction a;
    a.mechanism = mechanism;
    const Mechanism* m = s.mechanism(mechanism);
    a.idealized = true;
    if (!m)
        return a;
    const json& p = m->parameters;
    if (p.contains("switchTime") && p.at("switchTime").is_number())
        a.duration = std::max(0.0, p.at("switchTime").get<double>());
    if (p.contains("switchEnergy") && p.at("switchEnergy").is_number())
        a.energy = std::max(0.0, p.at("switchEnergy").get<double>());
    a.idealized = m->kind != MechanismKind::Actuator || !p.contains("switchTime");
    return a;
}

// A trapezoidal (or triangular) profile over the stroke within the limits, stretched to the
// given duration when it is longer than the shortest one.
void profile(JointMotion& m, double vmax, double amax, double duration)
{
    const double d = std::abs(m.to - m.from);
    if (d == 0) {
        m.profile = "none";
        m.duration = 0;
        return;
    }
    const double shortest = d >= vmax * vmax / amax ? d / vmax + vmax / amax : 2 * std::sqrt(d / amax);
    const double T = std::max(duration, shortest);
    // The peak speed v of a trapezoid of duration T and acceleration a: d = v (T - v / a).
    const double disc = amax * amax * T * T - 4 * amax * d;
    const double v = (amax * T - std::sqrt(std::max(0.0, disc))) / 2;
    m.duration = T;
    m.peakSpeed = v;
    m.acceleration = amax;
    m.profile = v * v / amax < d * (1 - 1e-12) ? "trapezoidal" : "triangular";
}

}  // namespace

double JointMotion::at(double t) const
{
    if (profile == "none" || duration <= 0)
        return t < start ? from : to;
    const double tau = std::clamp(t - start, 0.0, duration);
    const double sign = to >= from ? 1.0 : -1.0;
    if (profile.rfind("linear", 0) == 0)
        return from + (to - from) * tau / duration;
    const double a = acceleration, v = peakSpeed, ta = v / a;
    double s;
    if (tau < ta)
        s = 0.5 * a * tau * tau;
    else if (tau < duration - ta)
        s = 0.5 * a * ta * ta + v * (tau - ta);
    else {
        const double r = duration - tau;
        s = std::abs(to - from) - 0.5 * a * r * r;
    }
    return from + sign * s;
}

double JointMotion::speedAt(double t) const
{
    if (profile == "none" || duration <= 0 || t <= start || t >= start + duration)
        return 0.0;
    const double tau = t - start;
    const double sign = to >= from ? 1.0 : -1.0;
    if (profile.rfind("linear", 0) == 0)
        return (to - from) / duration;
    const double a = acceleration, v = peakSpeed, ta = v / a;
    if (tau < ta)
        return sign * a * tau;
    if (tau < duration - ta)
        return sign * v;
    return sign * a * (duration - tau);
}

ConfigurationState TransitionPlan::at(double t) const
{
    ConfigurationState st = start;
    auto apply = [&](const SwitchAction& a) {
        if (t < a.start + a.duration)
            return;
        if (a.kind == "connection")
            st.connections[a.item] = a.to;
        else if (a.kind == "material")
            st.materialStates[a.item] = a.to;
        else if (a.kind == "service") {
            if (a.to == "stowed")
                st.stowed.insert(a.item);
            else
                st.stowed.erase(a.item);
        }
    };
    for (const SwitchAction& a : releases)
        apply(a);
    for (const SwitchAction& a : engagements)
        apply(a);
    for (const JointMotion& m : motions)
        st.joints[m.joint] = m.at(t);
    // Passive joints (moved only through closed loops) are interpolated as a first guess.
    for (auto& [id, q] : st.joints) {
        bool commanded = false;
        for (const JointMotion& m : motions)
            commanded = commanded || m.joint == id;
        if (!commanded && start.joints.count(id) && target.joints.count(id)) {
            const double f = motionEnd > motionStart ? std::clamp((t - motionStart) / (motionEnd - motionStart), 0.0, 1.0)
                                                     : (t >= motionEnd ? 1.0 : 0.0);
            q = (1 - f) * start.joints.at(id) + f * target.joints.at(id);
        }
    }
    return st;
}

json TransitionPlan::toJson() const
{
    json motionsJson = json::array(), releasesJson = json::array(), engageJson = json::array();
    for (const JointMotion& m : motions)
        motionsJson.push_back({{"joint", m.joint}, {"mechanism", m.mechanism}, {"from", m.from}, {"to", m.to}, {"start", m.start},
                               {"duration", m.duration}, {"peakSpeed", m.peakSpeed}, {"acceleration", m.acceleration},
                               {"speedLimit", m.speedLimit}, {"accelerationLimit", m.accelerationLimit}, {"profile", m.profile}});
    auto actions = [](const std::vector<SwitchAction>& list) {
        json out = json::array();
        for (const SwitchAction& a : list)
            out.push_back({{"item", a.item}, {"kind", a.kind}, {"from", a.from}, {"to", a.to}, {"mechanism", a.mechanism},
                           {"start", a.start}, {"duration", a.duration}, {"energy", a.energy}, {"idealized", a.idealized}});
        return out;
    };
    return {{"from", from},           {"to", to},
            {"releases", actions(releases)}, {"motions", motionsJson},
            {"engagements", actions(engagements)},
            {"motionStart", motionStart}, {"motionEnd", motionEnd}, {"duration", duration},
            {"idealizations", idealizations}};
}

Result<TransitionPlan> planTransition(const Structure& s, const ConfigurationState& from, const ConfigurationState& to,
                                      const PlanSettings& settings)
{
    using R = Result<TransitionPlan>;
    for (const ConfigurationState* st : {&from, &to})
        if (const ValidationReport r = validateState(s, *st); !r.valid())
            return R::failure("plan refused: " + r.summary());
    TransitionPlan plan;
    plan.start = from;
    plan.target = to;
    plan.moving = from;
    const bool loops = std::any_of(s.constraints.begin(), s.constraints.end(), [](const GeometricConstraint& c) { return c.kind != ConstraintKind::Contact; });

    // Release and engagement actions; each mechanism switches one item at a time.
    std::map<std::string, double> busy;
    auto schedule = [&](SwitchAction a, double phaseStart, std::vector<SwitchAction>& into) {
        a.start = std::max(phaseStart, busy[a.mechanism]);
        busy[a.mechanism] = a.start + a.duration;
        if (a.idealized)
            plan.idealizations.push_back(a.kind + " " + a.item + " switched by " + (a.mechanism.empty() ? "nothing" : a.mechanism)
                                         + ": no switching model (instantaneous or stated time, stated energy)");
        into.push_back(std::move(a));
    };
    std::vector<std::pair<const Connection*, bool>> switching;  // connection, released (else engaged)
    for (const Connection& c : s.connections) {
        const std::string a = connectionState(c, from), b = connectionState(c, to);
        if (a == b)
            continue;
        const ConnectionState* sa = stateNamed(c, a);
        const ConnectionState* sb = stateNamed(c, b);
        switching.emplace_back(&c, rank(sb->engagement) <= rank(sa->engagement));
    }
    for (const auto& [c, released] : switching) {
        if (!released)
            continue;
        SwitchAction a = switchOf(s, c->mechanism);
        a.item = c->id;
        a.kind = "connection";
        a.from = connectionState(*c, from);
        a.to = connectionState(*c, to);
        plan.moving.connections[c->id] = a.to;
        schedule(a, 0.0, plan.releases);
    }
    for (const Component& c : s.components) {
        if (c.materialStates.empty() || from.materialStates.at(c.id) == to.materialStates.at(c.id))
            continue;
        const std::string target = to.materialStates.at(c.id);
        std::string mechanism;
        for (const MaterialState& m : c.materialStates)
            if (m.name == target)
                mechanism = m.mechanism;
        SwitchAction a = switchOf(s, mechanism);
        a.item = c.id;
        a.kind = "material";
        a.from = from.materialStates.at(c.id);
        a.to = target;
        plan.moving.materialStates[c.id] = target;
        schedule(a, 0.0, plan.releases);
    }
    double releaseEnd = 0.0;
    for (const SwitchAction& a : plan.releases)
        releaseEnd = std::max(releaseEnd, a.start + a.duration);
    plan.motionStart = releaseEnd;

    // Motions of the driven joints.
    std::vector<JointMotion> motions;
    for (const Joint& j : s.joints) {
        if (j.kind == JointKind::Fixed)
            continue;
        const double qa = from.joints.at(j.id), qb = to.joints.at(j.id);
        if (std::abs(qb - qa) <= 1e-15)
            continue;
        if (j.mechanism.empty()) {
            if (!loops)
                return R::failure("plan refused: passive joint " + j.id + " changes, and nothing commands it (no mechanism, no closed loop)");
            continue;  // moved through its loop
        }
        const Mechanism* m = s.mechanism(j.mechanism);
        JointMotion motion;
        motion.joint = j.id;
        motion.mechanism = j.mechanism;
        motion.from = qa;
        motion.to = qb;
        if (m->kind == MechanismKind::Manual) {
            motion.profile = "linear (idealized: manual)";
            motion.duration = settings.manualDuration;
            motion.peakSpeed = std::abs(qb - qa) / settings.manualDuration;
            plan.idealizations.push_back(j.id + " is moved by hand (" + m->id + "): an idealized linear motion, no force or energy");
        } else {
            auto a = actuatorCharacteristic(*m);
            if (!a)
                return R::failure("plan refused: " + a.message());
            const ActuatorKind needed = j.kind == JointKind::Prismatic ? ActuatorKind::Linear : ActuatorKind::Rotary;
            if (a.value().kind != needed)
                return R::failure("plan refused: " + j.id + " is " + toString(j.kind) + ", its actuator " + m->id + " is not "
                                  + (needed == ActuatorKind::Linear ? "linear" : "rotary"));
            motion.speedLimit = a.value().maxSpeed;
            motion.accelerationLimit = a.value().maxAcceleration;
            profile(motion, motion.speedLimit, motion.accelerationLimit, 0.0);
        }
        motions.push_back(motion);
    }
    double motionLength = 0.0;
    if (settings.sequencing == Sequencing::Synchronized) {
        for (const JointMotion& m : motions)
            motionLength = std::max(motionLength, m.duration);
        for (JointMotion& m : motions) {
            m.start = plan.motionStart;
            if (m.profile == "trapezoidal" || m.profile == "triangular")
                profile(m, m.speedLimit, m.accelerationLimit, motionLength);
            else if (m.profile.rfind("linear", 0) == 0)
                m.duration = motionLength;
        }
    } else {
        double t = plan.motionStart;
        for (JointMotion& m : motions) {
            m.start = t;
            t += m.duration;
        }
        motionLength = t - plan.motionStart;
    }
    plan.motions = motions;
    plan.motionEnd = plan.motionStart + motionLength;

    for (const auto& [c, released] : switching) {
        if (released)
            continue;
        SwitchAction a = switchOf(s, c->mechanism);
        a.item = c->id;
        a.kind = "connection";
        a.from = connectionState(*c, from);
        a.to = connectionState(*c, to);
        schedule(a, plan.motionEnd, plan.engagements);
    }
    for (const Component& c : s.components) {
        const bool inA = !from.stowed.count(c.id), inB = !to.stowed.count(c.id);
        if (inA == inB)
            continue;
        SwitchAction a = switchOf(s, c.stowMechanism);
        a.item = c.id;
        a.kind = "service";
        a.from = inA ? "in service" : "stowed";
        a.to = inB ? "in service" : "stowed";
        schedule(a, plan.motionEnd, plan.engagements);
    }
    plan.duration = plan.motionEnd;
    for (const SwitchAction& a : plan.engagements)
        plan.duration = std::max(plan.duration, a.start + a.duration);
    return plan;
}

Result<TransitionPlan> planTransition(const Structure& s, const std::string& a, const std::string& b, const PlanSettings& settings)
{
    const Configuration* ca = s.configuration(a);
    const Configuration* cb = s.configuration(b);
    if (!ca || !cb)
        return Result<TransitionPlan>::failure("plan refused: " + (ca ? b : a) + " is not a configuration");
    auto plan = planTransition(s, ca->state, cb->state, settings);
    if (plan) {
        plan.value().from = a;
        plan.value().to = b;
    }
    return plan;
}

}  // namespace resonant::programmable
