#include "programmable/Configurations.h"

#include "optimization/Evaluator.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/StructureDesign.h"
#include "programmable/Serialization.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <sstream>

namespace resonant::programmable {

using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(12);
    out << value;
    return out.str();
}

std::string vectorText(const Vec3& v) { return "(" + number(v.x()) + ", " + number(v.y()) + ", " + number(v.z()) + ")"; }

// The design with a different set of configurations, validated, as the next revision.
Status commitConfigurations(Structure& structure, Structure candidate, const std::string& operation, const std::string& item)
{
    const ValidationReport report = validateDesign(candidate);
    if (!report.valid())
        return Status::failure(operation + " refused: " + report.summary());
    candidate.revision = structure.revision + 1;
    candidate.history.push_back({candidate.revision, operation, {item}});
    structure = std::move(candidate);
    return Status::success();
}

std::string connectionState(const Connection& c, const ConfigurationState& state)
{
    auto it = state.connections.find(c.id);
    if (it != state.connections.end())
        return it->second;
    return c.states.empty() ? std::string() : c.states.front().name;
}

const ConnectionState* findState(const Connection& c, const std::string& name)
{
    auto it = std::find_if(c.states.begin(), c.states.end(), [&](const ConnectionState& s) { return s.name == name; });
    return it == c.states.end() ? nullptr : &*it;
}

}  // namespace

Mat4 jointMotion(const Joint& joint, double q)
{
    Mat4 m = Mat4::Identity();
    if (joint.kind == JointKind::Fixed)
        return m;
    const Vec3 axis = joint.axis.normalized();
    if (joint.kind == JointKind::Revolute)
        m.topLeftCorner<3, 3>() = Eigen::AngleAxisd(q, axis).toRotationMatrix();
    else
        m.topRightCorner<3, 1>() = q * axis;
    return m;
}

Result<std::map<std::string, Mat4>> worldPoses(const Structure& structure, const ConfigurationState& state)
{
    if (const ValidationReport report = validateState(structure, state); !report.valid())
        return Result<std::map<std::string, Mat4>>::failure("invalid state: " + report.summary());
    return placeComponents(structure, state);
}

Result<std::map<std::string, Mat4>> placeComponents(const Structure& structure, const ConfigurationState& state)
{
    using R = Result<std::map<std::string, Mat4>>;
    std::map<std::string, Mat4> poses;
    // Resolves a component's pose after its parent's; the depth bound refuses a cycle.
    std::function<Status(const std::string&, std::size_t)> resolve = [&](const std::string& id, std::size_t depth) -> Status {
        if (poses.count(id))
            return Status::success();
        if (depth > structure.joints.size())
            return Status::failure(id + ": the joint chain is a cycle");
        const Component* c = structure.component(id);
        if (!c)
            return Status::failure(id + " is not a component");
        Mat4 parent = Mat4::Identity();
        const Joint* j = structure.parentJoint(id);
        if (j) {
            if (j->parent != kGround) {
                if (Status st = resolve(j->parent, depth + 1); !st)
                    return st;
                parent = poses.at(j->parent);
            }
            double q = 0.0;
            if (j->kind != JointKind::Fixed) {
                auto it = state.joints.find(j->id);
                if (it == state.joints.end())
                    return Status::failure(j->id + ": has no coordinate");
                q = it->second;
            }
            parent = parent * j->anchor.matrix() * jointMotion(*j, q);
        }
        poses[id] = parent * c->frame.matrix();
        return Status::success();
    };
    for (const Component& c : structure.components)
        if (Status st = resolve(c.id, 0); !st)
            return R::failure(st.message());
    return poses;
}

std::string designKey(const Structure& structure)
{
    json doc = toJson(structure);
    json design;
    for (const char* key : {"components", "joints", "connections", "mechanisms", "sensors", "constraints", "allowances", "envelope"})
        design[key] = doc[key];
    return optimization::contentKey(design);
}

std::string geometryRevision(const Structure& structure, const ConfigurationState& state)
{
    const json doc = toJson(structure);
    json g;
    for (const json& c : doc["components"])
        g["components"].push_back({{"id", c["id"]}, {"kind", c["kind"]}, {"frame", c["frame"]}, {"shape", c["shape"]}});
    for (const json& j : doc["joints"])
        g["joints"].push_back({{"id", j["id"]}, {"kind", j["kind"]}, {"parent", j["parent"]}, {"child", j["child"]},
                               {"anchor", j["anchor"]}, {"axis", j["axis"]}});
    g["constraints"] = doc["constraints"];
    g["coordinates"] = state.joints;
    g["stowed"] = state.stowed;
    return optimization::contentKey(g);
}

std::string materialRevision(const Structure& structure, const ConfigurationState& state)
{
    const json doc = toJson(structure);
    json m;
    for (const json& c : doc["components"])
        m["components"].push_back({{"id", c["id"]}, {"material", c["material"]}, {"materialStates", c["materialStates"]}});
    m["states"] = state.materialStates;
    return optimization::contentKey(m);
}

std::string topologyRevision(const Structure& structure, const ConfigurationState& state)
{
    const json doc = toJson(structure);
    json t;
    t["connections"] = doc["connections"];
    json states = json::object();
    for (const Connection& c : structure.connections)
        states[c.id] = connectionState(c, state);
    t["states"] = states;
    return optimization::contentKey(t);
}

std::optional<std::string> matchingConfiguration(const Structure& structure, const ConfigurationState& state, double tolerance)
{
    for (const Configuration& c : structure.configurations) {
        const ConfigurationState& s = c.state;
        if (s.connections != state.connections || s.materialStates != state.materialStates || s.stowed != state.stowed
            || s.joints.size() != state.joints.size())
            continue;
        bool same = true;
        for (const auto& [id, q] : s.joints) {
            auto it = state.joints.find(id);
            if (it == state.joints.end() || std::abs(it->second - q) > tolerance) {
                same = false;
                break;
            }
        }
        if (same)
            return c.id;
    }
    return std::nullopt;
}

Status saveConfiguration(Structure& structure, const std::string& id, const std::string& name, const std::string& intent)
{
    Configuration c;
    c.id = id;
    c.name = name;
    c.intent = intent;
    c.state = structure.current;
    if (Status st = defineConfiguration(structure, std::move(c)); !st)
        return st;
    structure.currentConfiguration = id;
    return Status::success();
}

Status defineConfiguration(Structure& structure, Configuration configuration)
{
    if (configuration.id.empty())
        return Status::failure("define configuration refused: a configuration needs an id");
    if (structure.usesId(configuration.id) || structure.retiredIds.count(configuration.id) || configuration.id == kGround)
        return Status::failure("define configuration refused: " + configuration.id + ": the id is in use or retired");
    if (const ConfigurationCheck check = checkConfiguration(structure, configuration.state); !check.valid)
        return Status::failure("define configuration refused: " + configuration.id + ": " + check.summary());
    Structure candidate = structure;
    configuration.structureRevision = structure.revision + 1;
    const std::string id = configuration.id;
    candidate.configurations.push_back(std::move(configuration));
    return commitConfigurations(structure, std::move(candidate), "define configuration", id);
}

Status removeConfiguration(Structure& structure, const std::string& id)
{
    if (!structure.configuration(id))
        return Status::failure("remove configuration refused: " + id + " is not a configuration");
    Structure candidate = structure;
    candidate.configurations.erase(std::remove_if(candidate.configurations.begin(), candidate.configurations.end(),
                                                  [&](const Configuration& c) { return c.id == id; }),
                                   candidate.configurations.end());
    candidate.retiredIds.insert(id);
    if (candidate.currentConfiguration == id)
        candidate.currentConfiguration.clear();
    return commitConfigurations(structure, std::move(candidate), "remove configuration", id);
}

Status setCurrentState(Structure& structure, const ConfigurationState& state, const std::string& cause)
{
    if (const ConfigurationCheck check = checkConfiguration(structure, state); !check.valid)
        return Status::failure("set state refused: " + check.summary());
    TransitionRecord record;
    record.from = structure.currentConfiguration;
    record.to = matchingConfiguration(structure, state).value_or("");
    record.fidelity = TransitionFidelity::Idealized;
    record.cause = cause;
    record.structureRevision = structure.revision;
    record.details = {{"geometryFrom", geometryRevision(structure, structure.current)},
                      {"geometryTo", geometryRevision(structure, state)},
                      {"topologyFrom", topologyRevision(structure, structure.current)},
                      {"topologyTo", topologyRevision(structure, state)},
                      {"note", "placed in the state, not moved there: the path is not modelled"}};
    structure.transitions.push_back(std::move(record));
    structure.current = state;
    structure.currentConfiguration = structure.transitions.back().to;
    return Status::success();
}

Status restoreConfiguration(Structure& structure, const std::string& id, const std::string& cause)
{
    const Configuration* c = structure.configuration(id);
    if (!c)
        return Status::failure("restore refused: " + id + " is not a configuration");
    if (const ValidationReport report = validateState(structure, c->state); !report.valid())
        return Status::failure("restore refused: " + id + " is stale (saved for revision " + std::to_string(c->structureRevision)
                               + "): " + report.summary());
    const ConfigurationState state = c->state;
    if (Status st = setCurrentState(structure, state, cause); !st)
        return st;
    structure.currentConfiguration = id;
    structure.transitions.back().to = id;
    return Status::success();
}

Result<Comparison> compareStates(const Structure& structure, const ConfigurationState& a, const ConfigurationState& b,
                                 const std::string& labelA, const std::string& labelB, double tolerance)
{
    using R = Result<Comparison>;
    auto posesA = worldPoses(structure, a);
    if (!posesA)
        return R::failure(labelA + ": " + posesA.message());
    auto posesB = worldPoses(structure, b);
    if (!posesB)
        return R::failure(labelB + ": " + posesB.message());

    Comparison out;
    out.a = labelA;
    out.b = labelB;
    out.geometryA = geometryRevision(structure, a);
    out.geometryB = geometryRevision(structure, b);
    out.materialA = materialRevision(structure, a);
    out.materialB = materialRevision(structure, b);
    out.topologyA = topologyRevision(structure, a);
    out.topologyB = topologyRevision(structure, b);

    auto note = [&](Difference d) {
        if (d.mechanisms.empty() && d.category != "displacement" && d.category != "rotation")
            out.unexplained.push_back(d.item);
        out.differences.push_back(std::move(d));
    };

    std::set<std::string> moved;  // joints whose coordinate changed
    for (const Joint& j : structure.joints) {
        if (j.kind == JointKind::Fixed)
            continue;
        const double qa = a.joints.at(j.id), qb = b.joints.at(j.id);
        if (std::abs(qb - qa) <= tolerance)
            continue;
        moved.insert(j.id);
        Difference d;
        d.category = "joint";
        d.item = j.id;
        d.from = number(qa);
        d.to = number(qb);
        d.magnitude = std::abs(qb - qa);
        d.unit = j.kind == JointKind::Revolute ? "rad" : "m";
        if (!j.mechanism.empty())
            d.mechanisms.push_back(j.mechanism);
        d.meaning = toString(j.kind) + " joint " + (j.name.empty() ? j.id : j.name) + " moved";
        note(std::move(d));
    }

    for (const Component& c : structure.components) {
        const Mat4& pa = posesA.value().at(c.id);
        const Mat4& pb = posesB.value().at(c.id);
        const Vec3 ta = pa.topRightCorner<3, 1>(), tb = pb.topRightCorner<3, 1>();
        const Mat3 relative = pa.topLeftCorner<3, 3>().transpose() * pb.topLeftCorner<3, 3>();
        const double angle = std::acos(std::clamp((relative.trace() - 1.0) / 2.0, -1.0, 1.0));
        const double translation = (tb - ta).norm();
        if (translation <= tolerance && angle <= tolerance)
            continue;
        // The mechanisms of the moved joints on the component's chain to the ground.
        std::vector<std::string> mechanisms, joints;
        std::string at = c.id;
        for (std::size_t guard = 0; at != kGround && guard <= structure.joints.size(); ++guard) {
            const Joint* j = structure.parentJoint(at);
            if (!j)
                break;
            if (moved.count(j->id)) {
                joints.push_back(j->id);
                if (!j->mechanism.empty() && std::find(mechanisms.begin(), mechanisms.end(), j->mechanism) == mechanisms.end())
                    mechanisms.push_back(j->mechanism);
            }
            at = j->parent;
        }
        std::string through;
        for (const std::string& j : joints)
            through += (through.empty() ? "" : ", ") + j;
        if (translation > tolerance) {
            Difference d;
            d.category = "displacement";
            d.item = c.id;
            d.from = vectorText(ta);
            d.to = vectorText(tb);
            d.magnitude = translation;
            d.unit = "m";
            d.mechanisms = mechanisms;
            d.meaning = "the frame origin moved through joint(s) " + through;
            note(std::move(d));
        }
        if (angle > tolerance) {
            Difference d;
            d.category = "rotation";
            d.item = c.id;
            d.magnitude = angle;
            d.unit = "rad";
            d.mechanisms = mechanisms;
            d.meaning = "the component turned through joint(s) " + through;
            note(std::move(d));
        }
    }

    for (const Connection& c : structure.connections) {
        const std::string sa = connectionState(c, a), sb = connectionState(c, b);
        if (sa == sb)
            continue;
        const ConnectionState* from = findState(c, sa);
        const ConnectionState* to = findState(c, sb);
        Difference d;
        d.category = (c.a == kGround || c.b == kGround) ? "boundary" : "connection";
        d.item = c.id;
        d.from = sa + " (" + (from ? toString(from->engagement) : std::string("?")) + ")";
        d.to = sb + " (" + (to ? toString(to->engagement) : std::string("?")) + ")";
        if (!c.mechanism.empty())
            d.mechanisms.push_back(c.mechanism);
        d.meaning = to ? to->meaning : std::string();
        note(std::move(d));
    }

    for (const Component& c : structure.components) {
        if (c.materialStates.empty())
            continue;
        const std::string ma = a.materialStates.at(c.id), mb = b.materialStates.at(c.id);
        if (ma == mb)
            continue;
        auto it = std::find_if(c.materialStates.begin(), c.materialStates.end(), [&](const MaterialState& m) { return m.name == mb; });
        Difference d;
        d.category = "material";
        d.item = c.id;
        d.from = ma;
        d.to = mb;
        if (it != c.materialStates.end() && !it->mechanism.empty()) {
            d.mechanisms.push_back(it->mechanism);
            d.meaning = it->meaning;
        }
        note(std::move(d));
    }

    for (const Component& c : structure.components)
        for (const auto& [key, p] : c.parameters) {
            if (p.joint.empty())
                continue;
            const double va = parameterValue(c, key, a), vb = parameterValue(c, key, b);
            if (std::abs(vb - va) <= tolerance * std::max(1.0, std::abs(va)))
                continue;
            Difference d;
            d.category = "parameter";
            d.item = c.id + "/" + key;
            d.from = number(va);
            d.to = number(vb);
            d.magnitude = std::abs(vb - va);
            d.unit = p.unit;
            if (const Joint* j = structure.joint(p.joint); j && !j->mechanism.empty())
                d.mechanisms.push_back(j->mechanism);
            d.meaning = key + " of " + c.id + " set through joint " + p.joint;
            note(std::move(d));
        }

    for (const Component& c : structure.components) {
        const bool inA = a.stowed.count(c.id) == 0, inB = b.stowed.count(c.id) == 0;
        if (inA == inB)
            continue;
        Difference d;
        d.category = "service";
        d.item = c.id;
        d.from = inA ? "in service" : "stowed";
        d.to = inB ? "in service" : "stowed";
        if (!c.stowMechanism.empty())
            d.mechanisms.push_back(c.stowMechanism);
        d.meaning = inB ? "put back in service" : "taken out of service (still present: mass and collisions)";
        note(std::move(d));
    }
    return out;
}

Result<Comparison> compareConfigurations(const Structure& structure, const std::string& a, const std::string& b, double tolerance)
{
    const Configuration* ca = structure.configuration(a);
    const Configuration* cb = structure.configuration(b);
    if (!ca || !cb)
        return Result<Comparison>::failure("compare refused: " + (ca ? b : a) + " is not a configuration");
    return compareStates(structure, ca->state, cb->state, a, b, tolerance);
}

json toJson(const Comparison& comparison)
{
    json differences = json::array();
    for (const Difference& d : comparison.differences)
        differences.push_back({{"category", d.category}, {"item", d.item}, {"from", d.from}, {"to", d.to},
                               {"magnitude", d.magnitude}, {"unit", d.unit}, {"mechanisms", d.mechanisms}, {"meaning", d.meaning}});
    return {{"a", comparison.a},
            {"b", comparison.b},
            {"differences", differences},
            {"unexplained", comparison.unexplained},
            {"sameGeometry", comparison.sameGeometry()},
            {"sameMaterial", comparison.sameMaterial()},
            {"sameTopology", comparison.sameTopology()},
            {"revisions",
             {{"geometry", {comparison.geometryA, comparison.geometryB}},
              {"material", {comparison.materialA, comparison.materialB}},
              {"topology", {comparison.topologyA, comparison.topologyB}}}}};
}

}  // namespace resonant::programmable
