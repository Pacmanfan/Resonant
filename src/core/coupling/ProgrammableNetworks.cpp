#include "coupling/ProgrammableNetworks.h"

#include "programmable/Configurations.h"

#include <cmath>
#include <functional>
#include <map>
#include <numeric>
#include <set>

namespace resonant::coupling {

using namespace programmable;

Result<ProgrammableNetwork> lumpedNetwork(const Structure& s, const ConfigurationState& state, const Vec3& direction)
{
    using R = Result<ProgrammableNetwork>;
    if (!(direction.norm() > 0))
        return R::failure("the network needs a direction");
    const Vec3 axis = direction.normalized();
    auto poses = worldPoses(s, state);
    if (!poses)
        return R::failure(poses.message());

    // Union-find over the ground (index 0) and the components.
    std::map<std::string, int> index{{kGround, 0}};
    for (const Component& c : s.components)
        index[c.id] = static_cast<int>(index.size());
    std::vector<int> parent(index.size());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> find = [&](int x) { return parent[x] == x ? x : parent[x] = find(parent[x]); };
    auto merge = [&](const std::string& a, const std::string& b) { parent[find(index.at(a))] = find(index.at(b)); };

    ProgrammableNetwork out;
    for (const Joint& j : s.joints) {
        if (j.kind == JointKind::Prismatic) {
            const Mat4 frame = (j.parent == kGround ? Mat4::Identity() : poses.value().at(j.parent)) * j.anchor.matrix();
            const Vec3 world = (frame.topLeftCorner<3, 3>() * j.axis).normalized();
            const double c = std::abs(world.dot(axis));
            if (c > 1 - 1e-9) {
                out.notes.push_back(j.id + ": slides along the direction - a free relative motion");
                continue;
            }
            if (c > 1e-9)
                return R::failure(j.id + ": slides at an angle to the direction; the one-dimensional network cannot represent it");
        }
        merge(j.parent, j.child);  // fixed, revolute and cross-direction prismatic joints carry translation
    }
    struct Element {
        std::string id;
        std::string a, b;
        ConnectionState st;
    };
    std::vector<Element> elements;
    for (const Connection& c : s.connections) {
        auto it = state.connections.find(c.id);
        const std::string name = it != state.connections.end() ? it->second : c.states.front().name;
        const ConnectionState* st = nullptr;
        for (const ConnectionState& x : c.states)
            if (x.name == name)
                st = &x;
        switch (st->engagement) {
        case Engagement::Disconnected: break;
        case Engagement::Rigid: merge(c.a, c.b); break;
        case Engagement::Compliant: elements.push_back({c.id, c.a, c.b, *st}); break;
        case Engagement::Contact:
            return R::failure(c.id + ": a contact is unilateral and not a linear element (use the nonlinear networks)");
        case Engagement::Controlled:
            return R::failure(c.id + ": a controlled connection's force comes from its actuator's loop, not from the network");
        }
    }
    const int ground = find(0);
    // The groups that carry mass, and the groups a spring or damper attaches to: a massless group
    // with nothing attached (an aperture, a resonator's mouth, a sensor's housing) is not part
    // of the mechanical network.
    std::map<int, double> groupMass;
    std::set<int> attached;
    for (const Component& c : s.components)
        groupMass[find(index.at(c.id))] += c.mass.mass;
    for (const Element& e : elements) {
        attached.insert(find(index.at(e.a)));
        attached.insert(find(index.at(e.b)));
    }
    std::map<int, int> coordinate;  // root -> coordinate index
    for (const Component& c : s.components) {
        const int root = find(index.at(c.id));
        if (root == ground) {
            out.grounded.push_back(c.id);
            continue;
        }
        if (!(groupMass[root] > 0) && !attached.count(root)) {
            out.notes.push_back(c.id + ": massless and joined to nothing elastic: not part of the network");
            continue;
        }
        if (!coordinate.count(root)) {
            coordinate[root] = static_cast<int>(out.coordinates.size());
            out.coordinates.push_back({});
            out.network.masses.push_back(0.0);
        }
        const int k = coordinate.at(root);
        out.coordinates[k].push_back(c.id);
        out.network.masses[k] += c.mass.mass;
    }
    for (std::size_t k = 0; k < out.coordinates.size(); ++k) {
        std::string name;
        for (const std::string& id : out.coordinates[k])
            name += (name.empty() ? "" : "+") + id;
        out.network.names.push_back(name);
        if (!(out.network.masses[k] > 0))
            return R::failure(name + ": a coordinate without mass");
    }
    auto coordinateOf = [&](const std::string& id) {
        const int root = find(index.at(id));
        return root == ground ? -1 : coordinate.at(root);
    };
    for (const Element& e : elements) {
        int i = coordinateOf(e.a), j = coordinateOf(e.b);
        if (i == j) {
            out.notes.push_back(e.id + ": both ends move together; the spring carries no force");
            continue;
        }
        if (i < 0)
            std::swap(i, j);
        if (e.st.stiffness > 0) {
            out.network.springs.push_back({e.id, i, j, e.st.stiffness});
            out.springs.push_back(e.id);
        }
        if (e.st.damping > 0)
            out.network.dampers.push_back({e.id, i, j, e.st.damping});
        if (e.st.rotationalStiffness > 0)
            out.notes.push_back(e.id + ": its rotational stiffness is not part of the translational network");
    }
    if (Status st = out.network.validate(); !st)
        return R::failure(st.message());
    return out;
}

}  // namespace resonant::coupling
