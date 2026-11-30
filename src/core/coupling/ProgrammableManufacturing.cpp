#include "coupling/ProgrammableManufacturing.h"

#include "matter/Manufacturing.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/Interference.h"
#include "programmable/Serialization.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <numbers>
#include <random>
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

// The smallest dimension of a shape: what a process must be able to make.
double smallestFeature(const Shape& s)
{
    switch (s.kind) {
    case ShapeKind::Box: return 2 * s.halfExtents.minCoeff();
    case ShapeKind::Sphere: return 2 * s.radius;
    case ShapeKind::Capsule:
    case ShapeKind::Cylinder: return 2 * s.radius;
    case ShapeKind::None: break;
    }
    return std::numeric_limits<double>::infinity();
}

std::string materialName(const Component& c)
{
    return c.material.source.empty() ? std::string("(no material)") : c.material.source + ":" + c.material.reference;
}

}  // namespace

json ManufacturingReport::toJson() const
{
    auto issues = [](const std::vector<ManufacturingIssue>& list) {
        json out = json::array();
        for (const ManufacturingIssue& i : list)
            out.push_back({{"item", i.item}, {"check", i.check}, {"message", i.message}});
        return out;
    };
    json t = json::array();
    for (const ToleranceResult& r : tolerance)
        t.push_back({{"component", r.component}, {"rmsError", r.rmsError}, {"maxError", r.maxError}});
    json w = json::array();
    for (const WearInterface& x : wear)
        w.push_back({{"item", x.item}, {"kind", x.kind}, {"cycles", x.cycles}});
    return {{"geometricallyValid", geometricallyValid}, {"manufacturable", manufacturable}, {"violations", issues(violations)},
            {"notAssessed", issues(notAssessed)}, {"assemblySequence", assemblySequence}, {"tolerance", t},
            {"wear", w}, {"materialPairs", materialPairs},
            {"note", "service life is not assessed: no fatigue or wear model; a cycle count is not a life"}};
}

ManufacturingReport manufacturingReport(const Structure& s, const ManufacturingSpec& spec)
{
    ManufacturingReport out;
    // Geometric validity of every saved configuration (and the clearance between moving parts).
    out.geometricallyValid = !s.configurations.empty();
    CheckSettings check;
    if (spec.minimumClearance)
        check.interference.clearance = *spec.minimumClearance;
    for (const Configuration& c : s.configurations) {
        const ConfigurationCheck plain = checkConfiguration(s, c.state);
        if (!plain.valid) {
            out.geometricallyValid = false;
            out.violations.push_back({c.id, "configuration", plain.summary()});
            continue;
        }
        if (spec.minimumClearance) {
            const ConfigurationCheck clear = checkConfiguration(s, c.state, check);
            for (const Contact& x : clear.interference.tooClose)
                out.violations.push_back({x.a + "|" + x.b, "clearance",
                                          "in " + c.id + " they are " + number(x.distance) + " m apart, less than the stated "
                                              + number(*spec.minimumClearance) + " m"});
        }
    }
    if (s.configurations.empty())
        out.notAssessed.push_back({"", "configuration", "no saved configuration to check"});
    if (!spec.minimumClearance)
        out.notAssessed.push_back({"", "clearance", "no minimum clearance stated"});
    // The process and the minimum feature.
    if (!spec.process.empty() && !matter::findProcessKind(spec.process))
        out.violations.push_back({spec.process, "process", "not a process kind of the catalog"});
    if (spec.minimumFeature) {
        for (const Component& c : s.components) {
            const double f = smallestFeature(c.shape);
            if (std::isfinite(f) && f < *spec.minimumFeature)
                out.violations.push_back({c.id, "minimum feature",
                                          "its smallest dimension " + number(f) + " m is below the stated " + number(*spec.minimumFeature) + " m"});
        }
    } else {
        out.notAssessed.push_back({"", "minimum feature", "no minimum feature size stated"});
    }
    out.notAssessed.push_back({"", "joint accessibility", "not modelled"});
    out.notAssessed.push_back({"", "assembly feasibility", "not modelled (the sequence below is the joint tree's order)"});
    out.notAssessed.push_back({"", "actuator placement", "not modelled"});
    out.notAssessed.push_back({"", "material compatibility", "galvanic and wear compatibility not modelled (the pairs are listed)"});
    out.notAssessed.push_back({"", "service life", "no fatigue or wear model"});

    // The assembly order: the joint tree from the ground, then placed components.
    std::deque<std::string> queue{kGround};
    std::set<std::string> seen{kGround};
    while (!queue.empty()) {
        const std::string at = queue.front();
        queue.pop_front();
        for (const Joint& j : s.joints)
            if (j.parent == at && !seen.count(j.child)) {
                seen.insert(j.child);
                out.assemblySequence.push_back(j.child);
                queue.push_back(j.child);
            }
        if (at == kGround)
            for (const Component& c : s.components)
                if (!s.parentJoint(c.id) && !seen.count(c.id)) {
                    seen.insert(c.id);
                    out.assemblySequence.push_back(c.id);
                    queue.push_back(c.id);
                }
    }
    // Materials meeting at joints and connections.
    std::set<std::string> pairs;
    auto pair = [&](const std::string& a, const std::string& b) {
        if (a == kGround || b == kGround)
            return;
        std::string x = materialName(*s.component(a)), y = materialName(*s.component(b));
        if (y < x)
            std::swap(x, y);
        pairs.insert(x + " / " + y);
    };
    for (const Joint& j : s.joints)
        pair(j.parent, j.child);
    for (const Connection& c : s.connections)
        pair(c.a, c.b);
    out.materialPairs.assign(pairs.begin(), pairs.end());

    // Wear-sensitive interfaces: moving joints and switchable connections, with the cycles of
    // the recorded history (a change between successive recorded states).
    std::map<std::string, int> cycles;
    for (const TransitionRecord& t : s.transitions) {
        const Configuration* from = s.configuration(t.from);
        const Configuration* to = s.configuration(t.to);
        if (!from || !to)
            continue;
        for (const auto& [id, q] : to->state.joints)
            if (from->state.joints.count(id) && std::abs(from->state.joints.at(id) - q) > 1e-12)
                ++cycles[id];
        for (const auto& [id, st] : to->state.connections)
            if (from->state.connections.count(id) && from->state.connections.at(id) != st)
                ++cycles[id];
    }
    for (const Joint& j : s.joints)
        if (j.kind != JointKind::Fixed)
            out.wear.push_back({j.id, toString(j.kind) + " joint", cycles[j.id]});
    for (const Connection& c : s.connections)
        if (c.states.size() > 1)
            out.wear.push_back({c.id, "switchable connection", cycles[c.id]});

    // Tolerance: every movable joint off by up to the stated tolerance (uniform), in each saved
    // configuration; the error of each component's origin.
    if (spec.jointTolerance && *spec.jointTolerance > 0) {
        std::mt19937 rng(spec.seed);
        std::uniform_real_distribution<double> u(-1.0, 1.0);
        std::map<std::string, std::pair<double, double>> errors;  // sum of squares, max
        int n = 0;
        for (const Configuration& c : s.configurations) {
            auto nominal = worldPoses(s, c.state);
            if (!nominal)
                continue;
            for (int k = 0; k < spec.toleranceSamples; ++k) {
                ConfigurationState perturbed = c.state;
                for (auto& [id, q] : perturbed.joints)
                    q += *spec.jointTolerance * u(rng);
                auto poses = placeComponents(s, perturbed);
                if (!poses)
                    continue;
                ++n;
                for (const Component& comp : s.components) {
                    const double e = (poses.value().at(comp.id).topRightCorner<3, 1>() - nominal.value().at(comp.id).topRightCorner<3, 1>()).norm();
                    auto& [sq, mx] = errors[comp.id];
                    sq += e * e;
                    mx = std::max(mx, e);
                }
            }
        }
        for (const auto& [id, e] : errors)
            if (n > 0)
                out.tolerance.push_back({id, std::sqrt(e.first / n), e.second});
    } else {
        out.notAssessed.push_back({"", "tolerance", "no joint tolerance stated"});
    }
    const bool assessed = spec.minimumFeature.has_value() && spec.minimumClearance.has_value();
    out.manufacturable = !out.violations.empty() ? "no" : (assessed ? "yes" : "not assessed");
    return out;
}

geometry::NamedSolid shapeSolid(const Shape& shape, const Mat4& pose, const std::string& name, int segments)
{
    geometry::NamedSolid solid;
    solid.name = name;
    auto add = [&](const Vec3& local) {
        solid.positions.push_back(pose.topLeftCorner<3, 3>() * local + pose.topRightCorner<3, 1>());
        return static_cast<std::uint32_t>(solid.positions.size() - 1);
    };
    const int n = std::max(8, segments);
    switch (shape.kind) {
    case ShapeKind::Box: {
        const Vec3 h = shape.halfExtents;
        std::array<std::uint32_t, 8> v{};
        for (int i = 0; i < 8; ++i)
            v[static_cast<std::size_t>(i)] = add(Vec3((i & 1) ? h.x() : -h.x(), (i & 2) ? h.y() : -h.y(), (i & 4) ? h.z() : -h.z()));
        const int faces[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
        for (const auto& f : faces) {
            solid.triangles.push_back({v[f[0]], v[f[1]], v[f[2]]});
            solid.triangles.push_back({v[f[0]], v[f[2]], v[f[3]]});
        }
        break;
    }
    case ShapeKind::Cylinder: {
        const double h = shape.length / 2, r = shape.radius;
        const std::uint32_t c0 = add(Vec3(-h, 0, 0)), c1 = add(Vec3(h, 0, 0));
        std::vector<std::uint32_t> a, b;
        for (int i = 0; i < n; ++i) {
            const double t = 2 * std::numbers::pi * i / n;
            a.push_back(add(Vec3(-h, r * std::cos(t), r * std::sin(t))));
            b.push_back(add(Vec3(h, r * std::cos(t), r * std::sin(t))));
        }
        for (int i = 0; i < n; ++i) {
            const int k = (i + 1) % n;
            solid.triangles.push_back({c0, a[static_cast<std::size_t>(k)], a[static_cast<std::size_t>(i)]});
            solid.triangles.push_back({c1, b[static_cast<std::size_t>(i)], b[static_cast<std::size_t>(k)]});
            solid.triangles.push_back({a[static_cast<std::size_t>(i)], a[static_cast<std::size_t>(k)], b[static_cast<std::size_t>(k)]});
            solid.triangles.push_back({a[static_cast<std::size_t>(i)], b[static_cast<std::size_t>(k)], b[static_cast<std::size_t>(i)]});
        }
        break;
    }
    case ShapeKind::Sphere:
    case ShapeKind::Capsule: {
        // Latitude rings between the poles (an even number, so none lies on the equator): the
        // southern ones shifted by -h, the northern by +h - a sphere, or two hemispheres joined
        // by the capsule's cylinder.
        const double r = shape.radius, h = shape.kind == ShapeKind::Capsule ? shape.length / 2 : 0.0;
        const int rings = 2 * std::max(2, n / 4);
        std::vector<std::vector<std::uint32_t>> ring;
        const std::uint32_t south = add(Vec3(-h - r, 0, 0));
        for (int j = 1; j <= rings; ++j) {
            const double phi = std::numbers::pi * j / (rings + 1);
            const double x = -r * std::cos(phi) + (phi < std::numbers::pi / 2 ? -h : h), rho = r * std::sin(phi);
            std::vector<std::uint32_t> list;
            for (int i = 0; i < n; ++i) {
                const double t = 2 * std::numbers::pi * i / n;
                list.push_back(add(Vec3(x, rho * std::cos(t), rho * std::sin(t))));
            }
            ring.push_back(std::move(list));
        }
        const std::uint32_t north = add(Vec3(h + r, 0, 0));
        for (int i = 0; i < n; ++i) {
            const auto a = static_cast<std::size_t>(i), b = static_cast<std::size_t>((i + 1) % n);
            solid.triangles.push_back({south, ring.front()[b], ring.front()[a]});
            solid.triangles.push_back({north, ring.back()[a], ring.back()[b]});
            for (std::size_t j = 0; j + 1 < ring.size(); ++j) {
                solid.triangles.push_back({ring[j][a], ring[j][b], ring[j + 1][b]});
                solid.triangles.push_back({ring[j][a], ring[j + 1][b], ring[j + 1][a]});
            }
        }
        break;
    }
    case ShapeKind::None: break;
    }
    return solid;
}

Result<ExportedConfiguration> exportConfiguration(const Structure& s, const std::string& configuration, const std::string& format)
{
    using R = Result<ExportedConfiguration>;
    const Configuration* c = s.configuration(configuration);
    if (!c)
        return R::failure(configuration + " is not a configuration");
    if (format != "step" && format != "stl")
        return R::failure("the export format is step or stl");
    auto poses = worldPoses(s, c->state);
    if (!poses)
        return R::failure(poses.message());
    std::vector<geometry::NamedSolid> solids;
    for (const Component& comp : s.components) {
        if (comp.shape.kind == ShapeKind::None)
            continue;
        geometry::NamedSolid solid = shapeSolid(comp.shape, poses.value().at(comp.id), comp.id + "@" + configuration);
        solid.description = (comp.name.empty() ? comp.id : comp.name) + " (" + toString(comp.kind) + "), material "
                            + materialName(comp) + ", configuration " + configuration + (c->state.stowed.count(comp.id) ? ", stowed" : "");
        solids.push_back(std::move(solid));
    }
    if (solids.empty())
        return R::failure("no component has a shape to export");
    ExportedConfiguration out;
    geometry::StepHeader header;
    header.fileName = s.id + "-" + configuration + ".stp";
    header.description = s.name + ", configuration " + configuration + " (design revision " + std::to_string(s.revision) + ")";
    auto cad = format == "step" ? geometry::writeStepSolids(solids, header) : geometry::writeStlSolids(solids);
    if (!cad)
        return R::failure(cad.message());
    out.cad = cad.take();
    json doc = toJson(s);
    out.assembly = {{"format", "resonant.programmable-assembly"},
                    {"version", 1},
                    {"structure", s.id},
                    {"designRevision", s.revision},
                    {"configuration", configuration},
                    {"geometryRevision", geometryRevision(s, c->state)},
                    {"solids", json::array()},
                    {"components", doc["components"]},
                    {"joints", doc["joints"]},
                    {"connections", doc["connections"]},
                    {"constraints", doc["constraints"]},
                    {"mechanisms", doc["mechanisms"]},
                    {"configurations", doc["configurations"]}};
    for (const geometry::NamedSolid& solid : solids)
        out.assembly["solids"].push_back(solid.name);
    out.lost = {"the CAD file holds each component as a faceted solid at its pose in this configuration: no assembly tree",
                "joint definitions, limits and mechanisms are not in the CAD file (they are in the assembly document)",
                "connection states, other configurations and dynamic behaviour are not in the CAD file",
                "curved shapes are faceted (polygons of 24 segments)"};
    return out;
}

}  // namespace resonant::coupling
