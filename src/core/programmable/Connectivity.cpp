#include "programmable/Connectivity.h"

#include "programmable/StructureDesign.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <deque>
#include <functional>
#include <numeric>
#include <set>

namespace resonant::programmable {

using nlohmann::json;

namespace {

bool counted(const GraphEdge& e, EdgeSet set) { return set == EdgeSet::Active ? e.active : (e.active && e.bonded); }

std::map<std::string, int> indexOf(const ConnectivityGraph& g)
{
    std::map<std::string, int> index;
    for (std::size_t i = 0; i < g.nodes.size(); ++i)
        index[g.nodes[i]] = static_cast<int>(i);
    return index;
}

// Connected components by union-find over the counted edges, skipping one edge if given.
std::vector<int> labels(const ConnectivityGraph& g, EdgeSet set, int skip = -1)
{
    const auto index = indexOf(g);
    std::vector<int> parent(g.nodes.size());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> find = [&](int x) { return parent[x] == x ? x : parent[x] = find(parent[x]); };
    for (std::size_t k = 0; k < g.edges.size(); ++k) {
        if (static_cast<int>(k) == skip || !counted(g.edges[k], set))
            continue;
        parent[find(index.at(g.edges[k].a))] = find(index.at(g.edges[k].b));
    }
    std::vector<int> out(g.nodes.size());
    for (std::size_t i = 0; i < g.nodes.size(); ++i)
        out[i] = find(static_cast<int>(i));
    return out;
}

int countOf(const std::vector<int>& label) { return static_cast<int>(std::set<int>(label.begin(), label.end()).size()); }

const ConnectionState* stateNamed(const Connection& c, const std::string& name)
{
    for (const ConnectionState& s : c.states)
        if (s.name == name)
            return &s;
    return nullptr;
}

double stored(const ConnectionState& s, double x)
{
    if (s.engagement == Engagement::Compliant)
        return 0.5 * s.stiffness * x * x;
    if (s.engagement == Engagement::Contact && s.stiffness > 0 && x < 0)
        return 0.5 * s.stiffness * x * x;
    return 0.0;
}

}  // namespace

MechanicalElement mechanicalElement(const ConnectionState& s)
{
    MechanicalElement e;
    e.stiffness = s.stiffness;
    e.rotationalStiffness = s.rotationalStiffness;
    e.damping = s.damping;
    switch (s.engagement) {
    case Engagement::Disconnected:
        e.kind = "none";
        e.description = "no force between the two sides";
        break;
    case Engagement::Contact:
        e.kind = s.stiffness > 0 ? "unilateral-spring" : "unilateral-constraint";
        e.compression = true;
        e.description = s.stiffness > 0 ? "pushes back with its contact stiffness when pressed; transmits no pull"
                                        : "no interpenetration; transmits no pull";
        break;
    case Engagement::Compliant:
        e.kind = "spring-damper";
        e.tension = e.compression = true;
        e.description = "a spring-damper between the attachment points";
        break;
    case Engagement::Rigid:
        e.kind = "rigid-constraint";
        e.tension = e.compression = true;
        e.description = "the attachment points move together";
        break;
    case Engagement::Controlled:
        e.kind = "actuator-force";
        e.tension = e.compression = true;
        e.description = "a force set by the actuator, within its limits";
        break;
    }
    return e;
}

Result<ConnectivityGraph> connectivity(const Structure& s, const ConfigurationState& state)
{
    if (const ValidationReport r = validateState(s, state); !r.valid())
        return Result<ConnectivityGraph>::failure("invalid state: " + r.summary());
    ConnectivityGraph g;
    g.nodes.push_back(kGround);
    for (const Component& c : s.components)
        g.nodes.push_back(c.id);
    for (const Joint& j : s.joints)
        g.edges.push_back({j.id, "joint", j.parent, j.child, "", toString(j.kind), true, j.kind == JointKind::Fixed});
    for (const Connection& c : s.connections) {
        auto it = state.connections.find(c.id);
        const std::string name = it != state.connections.end() ? it->second : c.states.front().name;
        const ConnectionState* st = stateNamed(c, name);
        const Engagement e = st ? st->engagement : Engagement::Disconnected;
        g.edges.push_back({c.id, "connection", c.a, c.b, name, toString(e), e != Engagement::Disconnected, e == Engagement::Rigid});
    }
    return g;
}

TopologyMetrics analyzeTopology(const ConnectivityGraph& g, EdgeSet set)
{
    TopologyMetrics m;
    m.nodes = static_cast<int>(g.nodes.size());
    for (const std::string& n : g.nodes)
        m.degree[n] = 0;
    const auto index = indexOf(g);
    for (const GraphEdge& e : g.edges) {
        if (!counted(e, set))
            continue;
        ++m.edges;
        ++m.degree[e.a];
        ++m.degree[e.b];
        ++m.engagements[e.engagement];
    }
    const std::vector<int> label = labels(g, set);
    m.connectedComponents = countOf(label);
    std::map<int, std::vector<std::string>> groups;
    for (std::size_t i = 0; i < g.nodes.size(); ++i)
        groups[label[i]].push_back(g.nodes[i]);
    for (auto& [root, members] : groups) {
        std::sort(members.begin(), members.end());
        m.groups.push_back(members);
    }
    std::sort(m.groups.begin(), m.groups.end());
    const int ground = label[index.at(kGround)];
    for (std::size_t i = 0; i < g.nodes.size(); ++i)
        if (label[i] != ground)
            m.detachedFromGround.push_back(g.nodes[i]);
    m.independentLoops = m.edges - m.nodes + m.connectedComponents;
    for (std::size_t k = 0; k < g.edges.size(); ++k)
        if (counted(g.edges[k], set) && countOf(labels(g, set, static_cast<int>(k))) > m.connectedComponents)
            m.bridges.push_back(g.edges[k].id);
    if (m.nodes >= 2) {
        Eigen::MatrixXd L = Eigen::MatrixXd::Zero(m.nodes, m.nodes);
        for (const GraphEdge& e : g.edges) {
            if (!counted(e, set))
                continue;
            const int a = index.at(e.a), b = index.at(e.b);
            L(a, a) += 1;
            L(b, b) += 1;
            L(a, b) -= 1;
            L(b, a) -= 1;
        }
        Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> eig(L);
        const double lambda2 = eig.eigenvalues()(1);
        m.algebraicConnectivity = std::abs(lambda2) < 1e-10 ? 0.0 : lambda2;
    }
    return m;
}

std::vector<std::string> pathBetween(const ConnectivityGraph& g, const std::string& from, const std::string& to, EdgeSet set)
{
    const auto index = indexOf(g);
    if (!index.count(from) || !index.count(to))
        return {};
    std::vector<int> via(g.nodes.size(), -1);
    std::vector<bool> seen(g.nodes.size(), false);
    std::deque<int> queue{index.at(from)};
    seen[index.at(from)] = true;
    while (!queue.empty()) {
        const int n = queue.front();
        queue.pop_front();
        if (n == index.at(to))
            break;
        for (std::size_t k = 0; k < g.edges.size(); ++k) {
            const GraphEdge& e = g.edges[k];
            if (!counted(e, set))
                continue;
            const int a = index.at(e.a), b = index.at(e.b);
            const int other = a == n ? b : (b == n ? a : -1);
            if (other < 0 || seen[other])
                continue;
            seen[other] = true;
            via[other] = static_cast<int>(k);
            queue.push_back(other);
        }
    }
    if (!seen[index.at(to)] || from == to)
        return {};
    std::vector<std::string> path;
    for (int n = index.at(to); n != index.at(from);) {
        const GraphEdge& e = g.edges[via[n]];
        path.push_back(e.id);
        n = index.at(e.a) == n ? index.at(e.b) : index.at(e.a);
    }
    std::reverse(path.begin(), path.end());
    return path;
}

int edgeDisjointPaths(const ConnectivityGraph& g, const std::string& from, const std::string& to, EdgeSet set)
{
    const auto index = indexOf(g);
    if (!index.count(from) || !index.count(to) || from == to)
        return 0;
    const int n = static_cast<int>(g.nodes.size());
    // Unit capacities in both directions per undirected edge (a multigraph adds them up).
    std::vector<std::vector<int>> cap(n, std::vector<int>(n, 0));
    for (const GraphEdge& e : g.edges)
        if (counted(e, set) && e.a != e.b) {
            ++cap[index.at(e.a)][index.at(e.b)];
            ++cap[index.at(e.b)][index.at(e.a)];
        }
    const int s = index.at(from), t = index.at(to);
    int flow = 0;
    while (true) {
        std::vector<int> prev(n, -1);
        prev[s] = s;
        std::deque<int> q{s};
        while (!q.empty() && prev[t] < 0) {
            const int u = q.front();
            q.pop_front();
            for (int v = 0; v < n; ++v)
                if (prev[v] < 0 && cap[u][v] > 0) {
                    prev[v] = u;
                    q.push_back(v);
                }
        }
        if (prev[t] < 0)
            break;
        for (int v = t; v != s; v = prev[v]) {
            --cap[prev[v]][v];
            ++cap[v][prev[v]];
        }
        ++flow;
    }
    return flow;
}

TopologyChange compareTopology(const ConnectivityGraph& before, const ConnectivityGraph& after)
{
    TopologyChange c;
    std::map<std::string, const GraphEdge*> old;
    for (const GraphEdge& e : before.edges)
        old[e.id] = &e;
    for (const GraphEdge& e : after.edges) {
        auto it = old.find(e.id);
        if (it == old.end()) {
            if (e.active)
                c.activated.push_back(e.id);
            continue;
        }
        if (e.active && !it->second->active)
            c.activated.push_back(e.id);
        else if (!e.active && it->second->active)
            c.deactivated.push_back(e.id);
        else if (e.state != it->second->state)
            c.switched.push_back(e.id);
    }
    const TopologyMetrics a = analyzeTopology(before), b = analyzeTopology(after);
    c.componentsBefore = a.connectedComponents;
    c.componentsAfter = b.connectedComponents;
    const std::set<std::string> da(a.detachedFromGround.begin(), a.detachedFromGround.end());
    const std::set<std::string> db(b.detachedFromGround.begin(), b.detachedFromGround.end());
    for (const std::string& x : db)
        if (!da.count(x))
            c.newlyDetached.push_back(x);
    for (const std::string& x : da)
        if (!db.count(x))
            c.newlyAttached.push_back(x);
    return c;
}

SwitchingEffect switchingEffect(const ConnectionState& from, const ConnectionState& to, double extension, double relativeVelocity,
                                double reducedMass)
{
    SwitchingEffect e;
    e.storedBefore = stored(from, extension);
    e.storedAfter = stored(to, extension);
    if (e.storedAfter > e.storedBefore)
        e.supplied = e.storedAfter - e.storedBefore;
    else
        e.released = e.storedBefore - e.storedAfter;
    const bool stops = (to.engagement == Engagement::Rigid && from.engagement != Engagement::Rigid)
                       || (to.engagement == Engagement::Contact && to.stiffness == 0 && from.engagement == Engagement::Disconnected
                           && extension <= 0 && relativeVelocity > 0);
    if (stops) {
        e.impulse = reducedMass * relativeVelocity;
        e.impactLoss = 0.5 * reducedMass * relativeVelocity * relativeVelocity;
        e.handling = "the relative motion stops at the switch: a perfectly plastic impact (momentum kept, the relative "
                     "kinetic energy lost)";
    } else if (to.engagement == Engagement::Controlled) {
        e.handling = "the actuator's force acts from the switch on; nothing changes instantaneously";
    } else if (e.released > 0) {
        e.handling = "the stored energy is released into the motion of the two sides (the solver continues with the new "
                     "element and the same positions and velocities)";
    } else if (e.supplied > 0) {
        e.handling = "the switching mechanism supplies the energy stored in the newly engaged element";
    } else {
        e.handling = "positions and velocities continue; the new element acts from the switch on";
    }
    return e;
}

json toJson(const ConnectivityGraph& g)
{
    json edges = json::array();
    for (const GraphEdge& e : g.edges)
        edges.push_back({{"id", e.id}, {"kind", e.kind}, {"a", e.a}, {"b", e.b}, {"state", e.state},
                         {"engagement", e.engagement}, {"active", e.active}, {"bonded", e.bonded}});
    return {{"nodes", g.nodes}, {"edges", edges}};
}

json toJson(const TopologyMetrics& m)
{
    return {{"nodes", m.nodes},
            {"edges", m.edges},
            {"connectedComponents", m.connectedComponents},
            {"groups", m.groups},
            {"detachedFromGround", m.detachedFromGround},
            {"degree", m.degree},
            {"independentLoops", m.independentLoops},
            {"bridges", m.bridges},
            {"algebraicConnectivity", m.algebraicConnectivity},
            {"engagements", m.engagements},
            {"note", "graph connectivity only: not a stiffness and not a transmission"}};
}

}  // namespace resonant::programmable
