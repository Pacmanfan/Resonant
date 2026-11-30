#include "programmable/ConfigurationCheck.h"

#include "programmable/Configurations.h"

#include <cmath>
#include <sstream>

namespace resonant::programmable {

using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(6);
    out << value;
    return out.str();
}

Vec3 worldPoint(const std::map<std::string, Mat4>& poses, const std::string& id, const Vec3& local)
{
    if (id == kGround)
        return local;
    const Mat4& p = poses.at(id);
    return p.topLeftCorner<3, 3>() * local + p.topRightCorner<3, 1>();
}

}  // namespace

std::string ConfigurationCheck::summary() const
{
    std::string text;
    for (const std::string& p : problems)
        text += (text.empty() ? "" : "; ") + p;
    return text;
}

json ConfigurationCheck::toJson() const
{
    json c = json::array();
    for (const ConnectionIntegrity& x : connections)
        c.push_back({{"connection", x.connection}, {"state", x.state}, {"engagement", x.engagement}, {"gap", x.gap},
                     {"ok", x.ok}, {"message", x.message}});
    json k = json::array();
    for (const ConstraintResidual& r : constraints)
        k.push_back({{"id", r.id}, {"value", r.value}, {"unit", r.unit}, {"satisfied", r.satisfied}});
    json i = json::array();
    for (const Contact& x : interference.intersections)
        i.push_back({{"a", x.a}, {"b", x.b}});
    return {{"valid", valid}, {"problems", problems}, {"connections", c}, {"constraints", k}, {"intersections", i},
            {"outside", interference.outside}, {"minimumDistance", interference.minimumDistance}};
}

ConfigurationCheck checkConfiguration(const Structure& s, const ConfigurationState& state, const CheckSettings& settings)
{
    ConfigurationCheck out;
    out.stateRules = validateState(s, state);
    if (!out.stateRules.valid()) {
        out.problems.push_back(out.stateRules.summary());
        return out;
    }
    auto poses = worldPoses(s, state);
    if (!poses) {
        out.problems.push_back(poses.message());
        return out;
    }
    auto residuals = constraintResiduals(s, state, settings.closureTolerance);
    if (residuals) {
        out.constraints = residuals.take();
        for (const ConstraintResidual& r : out.constraints)
            if (!r.satisfied)
                out.problems.push_back("constraint " + r.id + " is not satisfied (residual " + number(r.value) + " " + r.unit
                                       + "): the passive joints do not close the loop");
    } else {
        out.problems.push_back(residuals.message());
    }
    for (const Connection& c : s.connections) {
        auto it = state.connections.find(c.id);
        const std::string name = it != state.connections.end() ? it->second : c.states.front().name;
        const ConnectionState* st = nullptr;
        for (const ConnectionState& x : c.states)
            if (x.name == name)
                st = &x;
        ConnectionIntegrity ci;
        ci.connection = c.id;
        ci.state = name;
        ci.engagement = toString(st->engagement);
        ci.gap = (worldPoint(poses.value(), c.a, c.pointA) - worldPoint(poses.value(), c.b, c.pointB)).norm();
        const double deviation = ci.gap - c.restLength;
        switch (st->engagement) {
        case Engagement::Rigid:
        case Engagement::Controlled:
            if (std::abs(deviation) > settings.engageTolerance) {
                ci.ok = false;
                ci.message = "cannot be engaged: its attachment points are " + number(ci.gap) + " m apart (engaged at "
                             + number(c.restLength) + " m)";
            }
            break;
        case Engagement::Contact:
            if (std::abs(deviation) > settings.engageTolerance) {
                ci.ok = false;
                ci.message = "declared in contact, but its attachment points are " + number(ci.gap) + " m apart (touching at "
                             + number(c.restLength) + " m)";
            }
            break;
        case Engagement::Compliant: ci.message = "extended by " + number(deviation) + " m from its rest length"; break;
        case Engagement::Disconnected: break;
        }
        if (!ci.ok)
            out.problems.push_back("connection " + c.id + " (" + name + ") " + ci.message);
        out.connections.push_back(std::move(ci));
    }
    auto report = interference(s, state, settings.interference);
    if (report) {
        out.interference = report.take();
        if (!out.interference.clear())
            out.problems.push_back(out.interference.summary());
    } else {
        out.problems.push_back(report.message());
    }
    out.valid = out.problems.empty();
    return out;
}

}  // namespace resonant::programmable
