#include "coupling/ProgrammableMechanics.h"

#include "mechanics/Analyses.h"
#include "mechanics/Buckling.h"
#include "mechanics/ElasticMaterial.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/Interference.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <numeric>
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

Vec3 apply(const Mat4& pose, const Vec3& local) { return pose.topLeftCorner<3, 3>() * local + pose.topRightCorner<3, 1>(); }

double beamLength(const Component& c)
{
    switch (c.shape.kind) {
    case ShapeKind::Capsule:
    case ShapeKind::Cylinder: return c.shape.length;
    case ShapeKind::Box: return 2 * c.shape.halfExtents.x();
    default: return 0.0;
    }
}

Result<mechanics::Section> sectionOf(const Component& c)
{
    using R = Result<mechanics::Section>;
    mechanics::Section s;
    auto param = [&](const char* key, double& into) {
        auto it = c.parameters.find(key);
        if (it == c.parameters.end())
            return false;
        into = it->second.value;
        return true;
    };
    if (param("area", s.area)) {
        if (!param("iy", s.iy) || !param("iz", s.iz) || !param("torsion", s.torsion))
            return R::failure(c.id + ": a stated section needs area, iy, iz and torsion");
        if (!param("polar", s.polar))
            s.polar = s.iy + s.iz;
        param("cy", s.cy);
        param("cz", s.cz);
        s.description = "stated section";
        return s;
    }
    if (c.shape.kind == ShapeKind::Cylinder || c.shape.kind == ShapeKind::Capsule) {
        const double r = c.shape.radius;
        s.area = std::numbers::pi * r * r;
        s.iy = s.iz = std::numbers::pi * std::pow(r, 4) / 4;
        s.torsion = s.polar = std::numbers::pi * std::pow(r, 4) / 2;
        s.cy = s.cz = r;
        s.circular = true;
        s.description = "solid circle of radius " + number(r) + " m (from the shape)";
        return s;
    }
    if (c.shape.kind == ShapeKind::Box) {
        const double by = 2 * c.shape.halfExtents.y(), bz = 2 * c.shape.halfExtents.z();
        s.area = by * bz;
        s.iz = bz * by * by * by / 12;  // bending in the local x-y plane
        s.iy = by * bz * bz * bz / 12;
        const double a = std::max(by, bz), b = std::min(by, bz);
        s.torsion = a * b * b * b * (1.0 / 3 - 0.21 * (b / a) * (1 - std::pow(b / a, 4) / 12));  // Roark, solid rectangle
        s.polar = s.iy + s.iz;
        s.cy = by / 2;
        s.cz = bz / 2;
        s.description = "solid rectangle " + number(by) + " x " + number(bz) + " m (from the shape)";
        return s;
    }
    return R::failure(c.id + ": a beam needs a capsule, cylinder or box shape, or a stated section");
}

const MaterialAssignment& assignmentOf(const Component& c, const ConfigurationState& state)
{
    if (!c.materialStates.empty()) {
        const std::string& name = state.materialStates.at(c.id);
        for (const MaterialState& m : c.materialStates)
            if (m.name == name)
                return m.material;
    }
    return c.material;
}

Result<mechanics::ElasticMaterial> elasticOf(const Component& c, const ConfigurationState& state, const MaterialLibrary& library)
{
    const MaterialAssignment& a = assignmentOf(c, state);
    if (a.source != "library")
        return Result<mechanics::ElasticMaterial>::failure(c.id + ": the frame model needs a library material (it has "
                                                           + (a.source.empty() ? std::string("none") : a.source) + ")");
    const Material* m = library.find(Id(a.reference));
    if (!m)
        return Result<mechanics::ElasticMaterial>::failure(c.id + ": the material " + a.reference + " is not in the library");
    return mechanics::elasticMaterialOf(*m);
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

int worldAxis(const Vec3& axis)
{
    const Vec3 a = axis.normalized().cwiseAbs();
    for (int i = 0; i < 3; ++i)
        if (a(i) > 1 - 1e-9)
            return i;
    return -1;
}

}  // namespace

Result<FrameModel> frameModel(const Structure& s, const ConfigurationState& state, const MaterialLibrary& library, const FrameSettings& settings)
{
    using R = Result<FrameModel>;
    auto posesResult = worldPoses(s, state);
    if (!posesResult)
        return R::failure(posesResult.message());
    const auto& poses = posesResult.value();
    FrameModel out;
    mechanics::StructuralModel& model = out.model;
    model.kind = mechanics::ElementKind::Frame;

    std::vector<Vec3> nodes;
    std::vector<int> parent;
    std::function<int(int)> find = [&](int x) { return parent[x] == x ? x : parent[x] = find(parent[x]); };
    auto merge = [&](int a, int b) { parent[find(a)] = find(b); };
    auto addNode = [&](const Vec3& p) {
        nodes.push_back(p);
        parent.push_back(static_cast<int>(parent.size()));
        return static_cast<int>(nodes.size()) - 1;
    };

    struct Beam {
        const Component* c;
        std::vector<int> nodes;
        int material = 0, section = 0;
        Vec3 up;
    };
    std::vector<Beam> beams;
    std::map<std::string, int> loneNode;  // non-beam component -> its node
    std::map<std::string, int> materialIndex;
    for (const Component& c : s.components) {
        if (c.kind != ComponentKind::Beam || state.stowed.count(c.id))
            continue;
        const double L = beamLength(c);
        if (!(L > 0))
            return R::failure(c.id + ": a beam needs a length (its shape along local x)");
        auto section = sectionOf(c);
        if (!section)
            return R::failure(section.message());
        auto elastic = elasticOf(c, state, library);
        if (!elastic)
            return R::failure(elastic.message());
        const std::string key = elastic.value().name + "|" + std::to_string(elastic.value().youngsModulus) + "|"
                                + std::to_string(elastic.value().density);
        if (!materialIndex.count(key)) {
            materialIndex[key] = static_cast<int>(model.materials.size());
            model.materials.push_back(elastic.value());
        }
        Beam b{&c, {}, materialIndex.at(key), static_cast<int>(model.sections.size()), Vec3::UnitZ()};
        model.sections.push_back(section.value());
        const Mat4& pose = poses.at(c.id);
        b.up = pose.topLeftCorner<3, 3>().col(1);
        const int n = std::max(1, settings.elementsPerBeam);
        for (int i = 0; i <= n; ++i)
            b.nodes.push_back(addNode(apply(pose, Vec3(-L / 2 + L * i / n, 0, 0))));
        beams.push_back(std::move(b));
    }
    auto beamOf = [&](const std::string& id) -> Beam* {
        for (Beam& b : beams)
            if (b.c->id == id)
                return &b;
        return nullptr;
    };
    // The node of a component at a world point: a beam's node within the tolerance; a non-beam
    // component's own node (created at its centre of mass) - it is rigid, any point maps there.
    auto nodeAt = [&](const std::string& id, const Vec3& p) -> int {
        if (Beam* b = beamOf(id)) {
            int best = -1;
            double distance = settings.nodeTolerance;
            for (int n : b->nodes)
                if ((nodes[n] - p).norm() <= distance) {
                    distance = (nodes[n] - p).norm();
                    best = n;
                }
            return best;
        }
        const Component* c = s.component(id);
        if (!c || state.stowed.count(id))
            return -1;
        auto it = loneNode.find(id);
        if (it != loneNode.end())
            return it->second;
        const int n = addNode(apply(poses.at(id), c->mass.centre));
        loneNode[id] = n;
        return n;
    };
    struct Support {
        int node;
        std::uint8_t mask;
        std::string item;
    };
    std::vector<Support> supports;
    struct Spring {
        int a, b;
        Vec3 direction;
        double k, kr;
        std::string label;
    };
    std::vector<Spring> springs;
    struct Release {
        std::string beam;
        int node;
        Vec3 axis;
        std::string joint;
    };
    std::vector<Release> releases;
    std::set<std::string> attached;  // components the frame model reaches

    for (const Joint& j : s.joints) {
        if (state.stowed.count(j.child))
            continue;
        const Mat4 frame = (j.parent == kGround ? Mat4::Identity() : poses.at(j.parent)) * j.anchor.matrix();
        const Vec3 at = frame.topRightCorner<3, 1>();
        const Vec3 axis = (frame.topLeftCorner<3, 3>() * j.axis).normalized();
        const bool locked = j.kind == JointKind::Fixed || !j.mechanism.empty();
        if (j.kind == JointKind::Prismatic && !locked)
            return R::failure(j.id + ": a free (passive) slider is a mechanism: the frame model cannot carry it");
        const int child = nodeAt(j.child, at);
        if (child < 0) {
            if (!beamOf(j.child) && !s.component(j.child)->mass.mass)
                continue;
            return R::failure(j.id + ": the joint is not at a node of " + j.child);
        }
        attached.insert(j.child);
        if (j.parent == kGround) {
            std::uint8_t mask = 0x3F;
            if (!locked) {  // a hinge to the ground: free about its axis, which must be a world axis
                const int w = worldAxis(axis);
                if (w < 0)
                    return R::failure(j.id + ": a hinge to the ground needs a world axis in the frame model");
                mask &= static_cast<std::uint8_t>(~(1u << (3 + w)));
            }
            supports.push_back({child, mask, j.id});
            continue;
        }
        const int parentNode = nodeAt(j.parent, at);
        if (parentNode < 0) {
            if (!beamOf(j.parent) && !s.component(j.parent)->mass.mass)
                continue;
            return R::failure(j.id + ": the joint is not at a node of " + j.parent);
        }
        attached.insert(j.parent);
        merge(child, parentNode);
        if (!locked && beamOf(j.child))
            releases.push_back({j.child, child, axis, j.id});
    }
    for (const Connection& c : s.connections) {
        const ConnectionState* st = stateOf(c, state);
        if (st->engagement == Engagement::Disconnected)
            continue;
        if (st->engagement == Engagement::Contact || st->engagement == Engagement::Controlled)
            return R::failure(c.id + ": a " + toString(st->engagement) + " connection is not a linear element of the frame model");
        auto world = [&](const std::string& id, const Vec3& local) { return id == kGround ? local : apply(poses.at(id), local); };
        const Vec3 pa = world(c.a, c.pointA), pb = world(c.b, c.pointB);
        const int na = c.a == kGround ? -1 : nodeAt(c.a, pa);
        const int nb = c.b == kGround ? -1 : nodeAt(c.b, pb);
        if ((c.a != kGround && na < 0) || (c.b != kGround && nb < 0))
            return R::failure(c.id + ": the connection is not at a node of its members");
        if (c.a != kGround)
            attached.insert(c.a);
        if (c.b != kGround)
            attached.insert(c.b);
        const int node = na >= 0 ? na : nb;
        const bool grounded = na < 0 || nb < 0;
        if (st->engagement == Engagement::Rigid) {
            if (grounded)
                supports.push_back({node, 0x3F, c.id});
            else
                merge(na, nb);
        } else {  // compliant
            const Vec3 line = pb - pa;
            springs.push_back({grounded ? node : na, grounded ? -1 : nb,
                               line.norm() > settings.nodeTolerance ? Vec3(line.normalized()) : Vec3(Vec3::Zero()), st->stiffness,
                               st->rotationalStiffness, c.id});
        }
    }

    // Compact the merged nodes.
    std::map<int, int> compact;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const int root = find(static_cast<int>(i));
        if (!compact.count(root)) {
            compact[root] = static_cast<int>(model.nodes.size());
            model.nodes.push_back(nodes[root]);
        }
    }
    auto mapped = [&](int n) { return compact.at(find(n)); };
    model.fixed.assign(model.nodes.size(), 0);
    for (const Beam& b : beams) {
        std::vector<int>& list = out.nodesOf[b.c->id];
        for (int n : b.nodes)
            list.push_back(mapped(n));
        for (std::size_t i = 0; i + 1 < b.nodes.size(); ++i) {
            mechanics::Element e;
            e.nodes[0] = mapped(b.nodes[i]);
            e.nodes[1] = mapped(b.nodes[i + 1]);
            e.material = b.material;
            e.section = b.section;
            e.up = b.up;
            out.elementsOf[b.c->id].push_back(static_cast<int>(model.elements.size()));
            model.elements.push_back(e);
        }
    }
    for (const Release& r : releases) {
        const std::vector<int>& elements = out.elementsOf.at(r.beam);
        const int node = mapped(r.node);
        for (int idx : {elements.front(), elements.back()}) {
            const mechanics::Element& e = model.elements[static_cast<std::size_t>(idx)];
            const int end = e.nodes[0] == node ? 0 : (e.nodes[1] == node ? 1 : -1);
            if (end < 0)
                continue;
            const Eigen::Matrix3d axes = mechanics::frameAxes(model, e);
            int bit = -1;
            for (int k = 0; k < 3; ++k)
                if (std::abs(axes.row(k).dot(r.axis)) > 1 - 1e-9)
                    bit = 3 + k;
            if (bit < 0)
                return R::failure(r.joint + ": a hinge about an axis that is not one of " + r.beam + "'s section axes");
            auto existing = std::find_if(model.releases.begin(), model.releases.end(), [&](const mechanics::FrameRelease& x) { return x.element == idx; });
            if (existing == model.releases.end()) {
                model.releases.push_back({idx, {0, 0}});
                existing = model.releases.end() - 1;
            }
            existing->ends[static_cast<std::size_t>(end)] |= static_cast<std::uint8_t>(1u << bit);
            break;
        }
    }
    for (const Support& sp : supports) {
        const int node = mapped(sp.node);
        model.fixed[static_cast<std::size_t>(node)] |= sp.mask;
        out.supportAt[node] = sp.item;
    }
    for (const Spring& sp : springs)
        model.springs.push_back({mapped(sp.a), sp.b < 0 ? -1 : mapped(sp.b), sp.direction, sp.k, sp.kr, sp.label});
    for (const auto& [id, n] : loneNode) {
        const Component* c = s.component(id);
        if (!attached.count(id))
            continue;
        const int node = mapped(n);
        out.nodesOf[id] = {node};
        if (c->mass.mass > 0) {
            const Mat3 rotation = poses.at(id).topLeftCorner<3, 3>();
            const Mat3 I = rotation * c->mass.inertia * rotation.transpose();
            model.pointMasses.push_back({node, c->mass.mass, Vec3(I(0, 0), I(1, 1), I(2, 2)), id});
        }
        // A node of its own (not merged into a member): no rotary stiffness of its own, so its
        // rotations are held; its translations move only along its springs.
        bool own = true;
        for (const Beam& b : beams)
            for (int bn : b.nodes)
                if (mapped(bn) == node)
                    own = false;
        if (!own)
            continue;
        model.fixed[static_cast<std::size_t>(node)] |= 0x38;
        bool isotropic = false;
        std::vector<Vec3> directions;
        for (const mechanics::NodeSpring& sp : model.springs)
            if (sp.a == node || sp.b == node) {
                if (sp.direction.isZero())
                    isotropic = true;
                else
                    directions.push_back(sp.direction);
            }
        if (!isotropic && !directions.empty()) {
            const int w = worldAxis(directions.front());
            for (const Vec3& d : directions)
                if (worldAxis(d) != w || w < 0)
                    return R::failure(id + ": its springs must share a world axis in the frame model");
            for (int k = 0; k < 3; ++k)
                if (k != w)
                    model.fixed[static_cast<std::size_t>(node)] |= static_cast<std::uint8_t>(1u << k);
            out.notes.push_back(id + " moves only along its spring (world axis " + std::to_string(w) + ")");
        }
    }
    for (const Component& c : s.components)
        if (c.kind != ComponentKind::Beam && c.mass.mass > 0 && !attached.count(c.id) && !state.stowed.count(c.id))
            out.notes.push_back(c.id + " is not joined to the frame in this configuration and is not part of its model");
    if (settings.planar)
        for (std::uint8_t& f : model.fixed)
            f |= static_cast<std::uint8_t>((1u << 2) | (1u << 3) | (1u << 4));
    if (Status st = model.validate(); !st)
        return R::failure(st.message());
    return out;
}

json StructuralResult::toJson() const
{
    json members_ = json::array();
    for (const MemberResult& m : members)
        members_.push_back({{"component", m.component}, {"maxStress", m.maxStress}, {"axialForce", m.axialForce},
                            {"strainEnergy", m.strainEnergy}, {"allowableStress", m.allowableStress}, {"utilization", m.utilization}});
    json reactions_ = json::array();
    for (const ReactionResult& r : reactions)
        reactions_.push_back({{"support", r.support}, {"force", {r.force.x(), r.force.y(), r.force.z()}},
                              {"moment", {r.moment.x(), r.moment.y(), r.moment.z()}}});
    auto finite = [](double x) { return std::isfinite(x) ? json(x) : json(); };
    return {{"fidelity", fidelity},
            {"mass", mass},
            {"compliance", compliance},
            {"strainEnergy", strainEnergy},
            {"maxDisplacement", maxDisplacement},
            {"monitoredDisplacement", finite(monitoredDisplacement)},
            {"effectiveStiffness", finite(effectiveStiffness)},
            {"effectiveDensity", finite(effectiveDensity)},
            {"stiffnessPerMass", finite(stiffnessPerMass)},
            {"members", members_},
            {"reactions", reactions_},
            {"frequenciesHz", frequenciesHz},
            {"bucklingFactor", bucklingFactor ? json(*bucklingFactor) : json()},
            {"valid", valid},
            {"issues", issues},
            {"notes", notes}};
}

namespace {

// The load patterns of a load case on a frame model: point loads at the members' nearest
// nodes; self weight lumped at the nodes (half of each element's mass at each end, the point
// masses at theirs).
Result<std::vector<mechanics::ForceInput>> loadsOf(const Structure& s, const ConfigurationState& state, const FrameModel& fm,
                                                   const LoadCase& load, std::vector<std::string>& notes)
{
    using R = Result<std::vector<mechanics::ForceInput>>;
    auto poses = worldPoses(s, state);
    if (!poses)
        return R::failure(poses.message());
    const mechanics::StructuralModel& m = fm.model;
    std::vector<mechanics::ForceInput> forces;
    for (const PointLoad& p : load.loads) {
        auto it = fm.nodesOf.find(p.component);
        if (it == fm.nodesOf.end())
            return R::failure("load on " + p.component + ": it is not part of the frame model in this configuration");
        const Vec3 at = apply(poses.value().at(p.component), p.point);
        int best = it->second.front();
        for (int n : it->second)
            if ((m.nodes[static_cast<std::size_t>(n)] - at).norm() < (m.nodes[static_cast<std::size_t>(best)] - at).norm())
                best = n;
        const double off = (m.nodes[static_cast<std::size_t>(best)] - at).norm();
        if (off > 1e-6)
            notes.push_back("the load on " + p.component + " acts at its nearest node, " + number(off) + " m from the stated point");
        if (p.force.norm() == 0)
            continue;
        mechanics::ForceInput f;
        f.label = p.component;
        double lost = 0.0;
        f.pattern = mechanics::forcePattern(m, static_cast<std::size_t>(best), p.force.normalized(), &lost);
        f.amplitude = p.force.norm();
        f.position = m.nodes[static_cast<std::size_t>(best)];
        f.direction = p.force.normalized();
        forces.push_back(std::move(f));
    }
    if (load.gravity.norm() > 0) {
        Eigen::VectorXd pattern = Eigen::VectorXd::Zero(static_cast<Eigen::Index>(m.dofCount()));
        auto add = [&](int node, double mass) {
            for (int d = 0; d < 3; ++d)
                if (!m.isFixed(static_cast<std::size_t>(node), d))
                    pattern(static_cast<Eigen::Index>(m.dof(static_cast<std::size_t>(node), d))) += mass * load.gravity(d);
        };
        for (const mechanics::Element& e : m.elements) {
            const double mass = m.materials[static_cast<std::size_t>(e.material)].density * m.sections[static_cast<std::size_t>(e.section)].area
                                * (m.nodes[static_cast<std::size_t>(e.nodes[1])] - m.nodes[static_cast<std::size_t>(e.nodes[0])]).norm();
            add(e.nodes[0], mass / 2);
            add(e.nodes[1], mass / 2);
        }
        for (const mechanics::PointMass& pm : m.pointMasses)
            add(pm.node, pm.mass);
        mechanics::ForceInput f;
        f.label = "self weight";
        f.pattern = pattern;
        f.amplitude = 1.0;
        forces.push_back(std::move(f));
        notes.push_back("self weight lumped at the nodes (half of each element's mass at each end)");
    }
    return forces;
}

}  // namespace

Result<StructuralResult> analyzeConfiguration(const Structure& s, const ConfigurationState& state, const MaterialLibrary& library,
                                              const LoadCase& load, const StructuralSettings& settings)
{
    using R = Result<StructuralResult>;
    auto fmResult = frameModel(s, state, library, settings.frame);
    if (!fmResult)
        return R::failure(fmResult.message());
    const FrameModel& fm = fmResult.value();
    const mechanics::StructuralModel& m = fm.model;
    StructuralResult out;
    out.notes = fm.notes;
    out.mass = m.totalMass();
    const mechanics::SystemMatrices system = mechanics::assemble(m);
    auto forces = loadsOf(s, state, fm, load, out.notes);
    if (!forces)
        return R::failure(forces.message());
    auto statics = mechanics::solveStatic(m, system, forces.value());
    if (!statics)
        return R::failure("the configuration does not carry the load case: " + statics.message()
                          + " (a mechanism, or a body without supports, in this configuration)");
    const Eigen::VectorXd& u = statics.value().displacement;
    out.compliance = statics.value().compliance;
    out.strainEnergy = 0.5 * out.compliance;
    out.maxDisplacement = statics.value().maxTranslation;
    // Members: stresses, axial forces, strain energy (1/2 u_e^T K_e u_e).
    for (const auto& [id, elements] : fm.elementsOf) {
        MemberResult r;
        r.component = id;
        for (int idx : elements) {
            const mechanics::Element& e = m.elements[static_cast<std::size_t>(idx)];
            const mechanics::ElementStress stress = mechanics::elementStress(m, e, u);
            r.maxStress = std::max(r.maxStress, stress.maxNormal);
            const double N = mechanics::frameAxialForce(m, e, u);
            if (std::abs(N) > std::abs(r.axialForce))
                r.axialForce = N;
            const mechanics::ElementMatrices em = mechanics::elementMatrices(m, e);
            Eigen::VectorXd ue(12);
            for (int q = 0; q < 2; ++q)
                for (int d = 0; d < 6; ++d)
                    ue(q * 6 + d) = u(static_cast<Eigen::Index>(m.dof(static_cast<std::size_t>(e.nodes[static_cast<std::size_t>(q)]), d)));
            r.strainEnergy += 0.5 * ue.dot(em.stiffness * ue);
        }
        const Component* c = s.component(id);
        if (auto it = c->parameters.find("allowableStress"); it != c->parameters.end() && it->second.value > 0) {
            r.allowableStress = it->second.value;
            r.utilization = r.maxStress / r.allowableStress;
            if (r.utilization > 1)
                out.issues.push_back(id + ": its stress " + number(r.maxStress) + " Pa exceeds the stated allowable " + number(r.allowableStress) + " Pa");
        } else {
            out.notes.push_back(id + ": no allowable stress stated - its stress is reported, not assessed");
        }
        out.members.push_back(r);
    }
    // Reactions: the internal forces at the fixed dofs minus the loads applied there.
    Eigen::VectorXd applied = Eigen::VectorXd::Zero(static_cast<Eigen::Index>(m.dofCount()));
    for (const mechanics::ForceInput& f : forces.value())
        applied += f.amplitude * f.pattern;
    const Eigen::VectorXd internal = mechanics::internalForces(m, u);
    for (const auto& [node, item] : fm.supportAt) {
        ReactionResult rr;
        rr.support = item;
        for (int d = 0; d < 6; ++d) {
            if (!m.isFixed(static_cast<std::size_t>(node), d))
                continue;
            const auto dof = static_cast<Eigen::Index>(m.dof(static_cast<std::size_t>(node), d));
            const double value = internal(dof) - applied(dof);
            (d < 3 ? rr.force(d) : rr.moment(d - 3)) = value;
        }
        out.reactions.push_back(rr);
    }
    for (const mechanics::NodeSpring& sp : m.springs)
        if (sp.b < 0) {
            ReactionResult rr;
            rr.support = sp.label;
            const Vec3 x = m.translation(u, static_cast<std::size_t>(sp.a));
            rr.force = sp.direction.isZero() ? Vec3(sp.stiffness * x) : Vec3(sp.stiffness * sp.direction.dot(x) * sp.direction);
            out.reactions.push_back(rr);
        }
    // The monitor: displacement, effective stiffness.
    if (settings.monitor) {
        auto it = fm.nodesOf.find(settings.monitor->component);
        if (it == fm.nodesOf.end())
            return R::failure("monitor " + settings.monitor->component + " is not part of the frame model");
        auto poses = worldPoses(s, state);
        const Vec3 at = apply(poses.value().at(settings.monitor->component), settings.monitor->point);
        int best = it->second.front();
        for (int n : it->second)
            if ((m.nodes[static_cast<std::size_t>(n)] - at).norm() < (m.nodes[static_cast<std::size_t>(best)] - at).norm())
                best = n;
        const Vec3 d = settings.monitor->direction.normalized();
        out.monitoredDisplacement = d.dot(m.translation(u, static_cast<std::size_t>(best)));
        Vec3 total = Vec3::Zero();
        for (const PointLoad& p : load.loads)
            total += p.force;
        const double alongLoad = total.dot(d);
        if (std::abs(out.monitoredDisplacement) > 0 && std::abs(alongLoad) > 0)
            out.effectiveStiffness = alongLoad / out.monitoredDisplacement;
        if (std::isfinite(out.effectiveStiffness) && out.mass > 0)
            out.stiffnessPerMass = out.effectiveStiffness / out.mass;
    }
    {
        Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
        auto poses = worldPoses(s, state);
        for (const Component& c : s.components) {
            if (c.shape.kind == ShapeKind::None || state.stowed.count(c.id))
                continue;
            Vec3 a, b;
            shapeBounds(c.shape, poses.value().at(c.id), a, b);
            lo = lo.cwiseMin(a);
            hi = hi.cwiseMax(b);
        }
        const Vec3 size = hi - lo;
        const double volume = size.x() * size.y() * size.z();
        if (std::isfinite(volume) && volume > 0)
            out.effectiveDensity = out.mass / volume;
    }
    // Modes.
    if (settings.modes > 0) {
        auto modal = mechanics::solveModal(m, system, settings.modes);
        if (modal)
            for (const mechanics::Mode& mode : modal.value().modes)
                out.frequenciesHz.push_back(mode.frequencyHz);
        else
            out.notes.push_back("modes not computed: " + modal.message());
    }
    // Buckling of the load case.
    if (settings.buckling) {
        auto buckling = mechanics::solveBuckling(m, system, u, 1);
        if (buckling) {
            out.bucklingFactor = buckling.value().modes.front().loadFactor;
            if (*out.bucklingFactor < settings.requiredBucklingFactor)
                out.issues.push_back("the load case times " + number(*out.bucklingFactor) + " buckles the frame (required "
                                     + number(settings.requiredBucklingFactor) + ")");
        } else {
            out.notes.push_back("buckling: " + buckling.message());
        }
    }
    out.valid = out.issues.empty();
    return out;
}

Result<ForcedResponse> forcedResponse(const Structure& s, const ConfigurationState& state, const MaterialLibrary& library,
                                      const PointLoad& force, const Monitor& monitor, const std::vector<double>& frequenciesHz,
                                      double dampingRatio, const FrameSettings& frame)
{
    using R = Result<ForcedResponse>;
    auto fmResult = frameModel(s, state, library, frame);
    if (!fmResult)
        return R::failure(fmResult.message());
    const FrameModel& fm = fmResult.value();
    std::vector<std::string> notes;
    LoadCase load;
    load.loads = {force};
    auto forces = loadsOf(s, state, fm, load, notes);
    if (!forces)
        return R::failure(forces.message());
    auto it = fm.nodesOf.find(monitor.component);
    if (it == fm.nodesOf.end())
        return R::failure("monitor " + monitor.component + " is not part of the frame model");
    auto poses = worldPoses(s, state);
    const Vec3 at = apply(poses.value().at(monitor.component), monitor.point);
    int best = it->second.front();
    for (int n : it->second)
        if ((fm.model.nodes[static_cast<std::size_t>(n)] - at).norm() < (fm.model.nodes[static_cast<std::size_t>(best)] - at).norm())
            best = n;
    const mechanics::SystemMatrices system = mechanics::assemble(fm.model);
    mechanics::HarmonicSettings hs;
    hs.frequenciesHz = frequenciesHz;
    hs.method = mechanics::HarmonicMethod::Modal;
    hs.damping.kind = mechanics::DampingKind::ModalRatio;
    hs.damping.zeta = dampingRatio;
    hs.keepFields = false;
    auto h = mechanics::solveHarmonic(fm.model, system, forces.value(),
                                      {mechanics::responseAt(fm.model, static_cast<std::size_t>(best), monitor.direction.normalized())}, hs);
    if (!h)
        return R::failure(h.message());
    ForcedResponse out;
    out.frequenciesHz = h.value().frequenciesHz;
    for (const Complex& x : h.value().responses.front())
        out.amplitude.push_back(std::abs(x));
    return out;
}

json LoadPathComparison::toJson() const
{
    json r = json::array();
    for (std::size_t i = 0; i < results.size(); ++i) {
        json j = results[i].toJson();
        j["configuration"] = configurations[i];
        r.push_back(std::move(j));
    }
    return {{"criterion", criterion}, {"best", best}, {"explanation", explanation}, {"results", r}};
}

Result<LoadPathComparison> compareLoadPaths(const Structure& s, const std::vector<std::string>& configurations, const MaterialLibrary& library,
                                            const LoadCase& load, const std::string& criterion, const StructuralSettings& settings)
{
    using R = Result<LoadPathComparison>;
    if (criterion != "stiffness" && criterion != "stress" && criterion != "efficiency")
        return R::failure("the criterion is stiffness, stress or efficiency");
    if ((criterion == "stiffness" || criterion == "efficiency") && !settings.monitor)
        return R::failure("comparing stiffness needs a monitor: where and along what the displacement is read");
    LoadPathComparison out;
    out.criterion = criterion;
    double bestScore = -std::numeric_limits<double>::infinity();
    for (const std::string& id : configurations) {
        const Configuration* c = s.configuration(id);
        if (!c)
            return R::failure(id + " is not a configuration");
        auto r = analyzeConfiguration(s, c->state, library, load, settings);
        out.configurations.push_back(id);
        if (!r) {
            StructuralResult failed;
            failed.issues.push_back(r.message());
            out.results.push_back(failed);
            out.explanation.push_back(id + ": " + r.message());
            continue;
        }
        const StructuralResult& res = r.value();
        double score = -std::numeric_limits<double>::infinity();
        std::string reading;
        if (criterion == "stiffness") {
            score = res.effectiveStiffness;
            reading = "effective stiffness " + number(res.effectiveStiffness) + " N/m";
        } else if (criterion == "efficiency") {
            score = res.stiffnessPerMass;
            reading = "stiffness per mass " + number(res.stiffnessPerMass) + " N/m/kg";
        } else {
            double worst = 0.0, worstStress = 0.0;
            bool utilization = true;
            for (const MemberResult& m : res.members) {
                worstStress = std::max(worstStress, m.maxStress);
                if (m.allowableStress > 0)
                    worst = std::max(worst, m.utilization);
                else
                    utilization = false;
            }
            score = utilization ? -worst : -worstStress;
            reading = utilization ? "largest utilization " + number(worst) : "largest stress " + number(worstStress) + " Pa";
        }
        out.explanation.push_back(id + ": " + reading + (res.valid ? "" : " - not valid: " + res.issues.front()));
        if (res.valid && std::isfinite(score) && score > bestScore) {
            bestScore = score;
            out.best = id;
        }
        out.results.push_back(res);
    }
    if (out.best.empty())
        out.explanation.push_back("no configuration is valid for this load case");
    return out;
}

}  // namespace resonant::coupling
