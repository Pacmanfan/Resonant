#include "coupling/DistributedVisualization.h"

#include "accounting/Conservation.h"
#include "coupling/DistributedAnalysis.h"
#include "coupling/DistributedResilience.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::coupling {

namespace vis = visualization;
using distributed::Domain;
using distributed::Node;
using distributed::OperatingMode;
using distributed::System;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);
constexpr const char* kConvention = "e^{+j omega t}";

std::string fmt(double v, int precision = 4)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

void common(vis::Metadata& m, const std::string& solver, const std::string& result, const std::string& resolution)
{
    m.sourceSolver = solver;
    if (result.empty())
        m.declareUnknown("source-result", "computed for the view; not stored as a project result");
    else
        m.sourceResult = result;
    m.declareUnknown("uncertainty", "the model states no error estimate of each value (its limitations are in the assumptions)");
    m.resolution = resolution;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
}

const std::vector<OperatingMode>& modes()
{
    static const std::vector<OperatingMode> m{OperatingMode::Off, OperatingMode::Standby, OperatingMode::Autonomous, OperatingMode::Coordinated,
                                              OperatingMode::Fallback, OperatingMode::Failed};
    return m;
}

std::vector<std::string> modeNames()
{
    std::vector<std::string> out;
    for (OperatingMode m : modes())
        out.emplace_back(distributed::nameOf(m));
    return out;
}

double modeIndex(OperatingMode m) { return static_cast<double>(std::find(modes().begin(), modes().end(), m) - modes().begin()); }

double modeIndex(int raw)
{
    for (size_t i = 0; i < modes().size(); ++i)
        if (static_cast<int>(modes()[i]) == raw)
            return static_cast<double>(i);
    return 0.0;
}

// The world position of an interface of the system as it is.
Vec3 endOf(const System& s, const distributed::Endpoint& e)
{
    const Node* n = s.node(e.node);
    if (!n)
        return Vec3::Zero();
    const auto* i = n->interface(e.interface);
    return i ? n->interfacePosition(*i) : n->position;
}

struct Lines {
    std::shared_ptr<std::vector<Vec3>> points = std::make_shared<std::vector<Vec3>>();
    vis::CellMesh mesh;
    std::vector<std::string> tuples;
    void add(const Vec3& a, const Vec3& b, const std::string& what)
    {
        const auto first = static_cast<std::uint32_t>(points->size());
        points->push_back(a);
        // A coupling between two interfaces at the same place is drawn as a short segment.
        points->push_back((b - a).norm() > 1e-9 ? b : Vec3(b + Vec3(1e-3, 0.0, 0.0)));
        mesh.addCell(vis::CellType::Line, {first, first + 1});
        tuples.push_back(what);
    }
    std::shared_ptr<const vis::Geometry> geometry()
    {
        mesh.points = points;
        return std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(mesh));
    }
};

Status valid(const vis::FieldDataset& d)
{
    if (Status s = d.validate(); !s)
        return Status::failure(d.id + ": " + s.message());
    return Status::success();
}

}  // namespace

// --- the plane -------------------------------------------------------------------------------------

Result<FieldPlane> fieldPlaneFromJson(const json& j)
{
    using R = Result<FieldPlane>;
    FieldPlane p;
    auto vecOf = [&](const char* key, Vec3& out) -> Status {
        if (!j.contains(key))
            return Status::success();
        const json& v = j[key];
        if (!v.is_array() || v.size() != 3)
            return Status::failure(std::string("plane ") + key + ": [x, y, z] (m)");
        out = Vec3(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
        return Status::success();
    };
    if (!j.is_object())
        return R::failure("a plane is {\"origin\", \"u\", \"v\", \"nu\", \"nv\"}");
    for (const char* k : {"origin", "u", "v"})
        if (Status s = vecOf(k, k[0] == 'o' ? p.origin : k[0] == 'u' ? p.u : p.v); !s)
            return R::failure(s.message());
    p.nu = j.value("nu", 41);
    p.nv = j.value("nv", 41);
    if (p.nu < 2 || p.nv < 2 || p.nu > 201 || p.nv > 201)
        return R::failure("a plane has 2 to 201 samples along each edge");
    if (p.u.cross(p.v).norm() < 1e-12)
        return R::failure("the plane's edges u and v must not be parallel");
    return p;
}

FieldPlane automaticPlane(const System& s)
{
    FieldPlane p;
    if (s.nodes.empty())
        return p;
    Vec3 lo = s.nodes.front().position, hi = lo;
    for (const auto& n : s.nodes) {
        lo = lo.cwiseMin(n.position);
        hi = hi.cwiseMax(n.position);
    }
    // At the lowest node's height, so every node stands on or above the plane: at the nodes' mean height the opaque
    // field hid the nodes below it - in CAN-1 the target, the monitor, N1 and the coordinator (REQ-AUTO-20261206-006).
    const double z = lo.z();
    const double margin = std::max(0.5, 0.25 * std::max(hi.x() - lo.x(), hi.y() - lo.y()));
    p.origin = Vec3(lo.x() - margin, lo.y() - margin, z);
    p.u = Vec3(hi.x() - lo.x() + 2.0 * margin, 0.0, 0.0);
    p.v = Vec3(0.0, hi.y() - lo.y() + 2.0 * margin, 0.0);
    return p;
}

// --- the particle velocity ------------------------------------------------------------------------

Eigen::Vector3cd particleVelocityAt(const NetworkSolution& s, const Vec3& point)
{
    Eigen::Vector3cd v = Eigen::Vector3cd::Zero();
    const double w = 2.0 * kPi * s.frequency, rho = s.medium.density;
    const double k = w / s.medium.soundSpeed, alpha = s.attenuation ? s.medium.attenuation : 0.0;
    for (size_t r = 0; r < s.sourcePositions.size(); ++r) {
        const Vec3 d = point - s.sourcePositions[r];
        const double dist = d.norm();
        if (dist < 1e-9)
            continue;
        NetworkSolution one;
        one.medium = s.medium;
        one.frequency = s.frequency;
        one.attenuation = s.attenuation;
        one.sourcePositions = {s.sourcePositions[r]};
        one.sourceFlows = {s.sourceFlows[r]};
        const Complex p = fieldAt(one, point);
        // p = A e^{-(jk + alpha) r} / r: dp/dr = -(jk + alpha + 1/r) p; v_r = -dp/dr / (j w rho).
        const Complex vr = (kJ * k + alpha + 1.0 / dist) * p / (kJ * w * rho);
        v += vr * (d / dist).cast<Complex>();
    }
    return v;
}

// --- the scene -------------------------------------------------------------------------------------

const DistributedSceneItem* DistributedScene::find(const std::string& id) const
{
    for (const auto& i : items)
        if (i.id == id)
            return &i;
    return nullptr;
}

json DistributedScene::toJson(bool values) const
{
    json list = json::array();
    for (const auto& i : items) {
        json j{{"domain", i.domain}, {"id", i.id}, {"title", i.title}, {"presentation", i.presentation}, {"quantity", i.dataset.metadata.quantity.name},
               {"unit", i.dataset.metadata.quantity.unit}, {"frames", i.dataset.frameCount()}, {"tuples", i.tuples},
               {"provenance", std::string(vis::toString(i.dataset.metadata.provenance))}, {"assumptions", i.dataset.metadata.assumptions}};
        if (!i.dataset.categories.empty())
            j["categories"] = i.dataset.categories;
        if (i.colorTop)
            j["colorRange"] = {{"minimum", 0.0}, {"maximum", *i.colorTop}, {"meaning", i.colorTopMeaning}};
        if (values)
            j["dataset"] = vis::toJson(i.dataset);
        list.push_back(std::move(j));
    }
    json stages = json::array(), bands = json::array();
    for (const auto& st : pathway.stages)
        stages.push_back({{"id", st.id}, {"name", st.name}, {"domain", st.domain}, {"column", st.column}, {"received", st.received}, {"passed", st.passed},
                          {"stored", st.stored}, {"dissipated", st.dissipated}, {"member", st.member}});
    for (const auto& b : pathway.bands)
        bands.push_back({{"from", b.from}, {"to", b.to}, {"role", b.role}, {"amount", b.amount}, {"width", b.width}});
    return {{"items", list},
            {"time", time},
            {"pathway", {{"unit", pathway.unit}, {"stages", stages}, {"bands", bands}, {"input", pathway.input}, {"output", pathway.output},
                         {"dissipated", pathway.dissipated}, {"residual", pathway.residual}, {"status", pathway.status}, {"notes", pathway.notes}}},
            {"notes", notes}};
}

Result<DistributedScene> distributedScene(const System& system, const DistributedSceneOptions& o)
{
    using R = Result<DistributedScene>;
    DistributedScene scene;
    const System& where = o.physical ? *o.physical : system;
    std::optional<NetworkSolution> own;
    const NetworkSolution* sol = o.solution;
    if (!sol) {
        auto solved = solveNetwork(where, o.frequencyHz, o.drive, o.network);
        if (!solved)
            return R::failure(solved.message());
        own = solved.take();
        sol = &*own;
    }
    const CoordinationRecord* rec = o.record;
    if (rec && !rec->time.empty())
        scene.time = rec->time.back();
    const std::string at = rec && !rec->time.empty() ? "the run at t = " + fmt(scene.time, 6) + " s" : "the solved steady state";
    const std::string solver = "coupling.solveNetwork (the distributed network operator, model version " + std::string(kDistributedNetworkModelVersion) + ")";
    const std::string result = rec ? "coordination run of " + rec->system : std::string();
    auto add = [&](std::string domain, std::string presentation, std::vector<std::string> tuples, vis::FieldDataset d) -> Status {
        if (Status s = valid(d); !s)
            return s;
        scene.items.push_back({std::move(domain), d.id, d.name, std::move(presentation), std::move(tuples), std::move(d)});
        return Status::success();
    };

    // --- network ----------------------------------------------------------------------------------
    auto nodePoints = std::make_shared<std::vector<Vec3>>();
    std::vector<std::string> nodeIds;
    for (const auto& n : where.nodes) {
        nodePoints->push_back(n.position);
        nodeIds.push_back(n.identity.id);
    }
    const auto nodeGeometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(nodePoints));
    {
        vis::FieldDataset d;
        d.id = "network/nodes";
        d.name = "Nodes by operating mode";
        d.geometry = nodeGeometry;
        common(d.metadata, rec ? "coupling.CoordinationEngine (the run's modes)" : "the system's description (declared modes)", result,
               std::to_string(nodeIds.size()) + " nodes");
        d.metadata.quantity = {"operating_mode", "operating mode", "1"};
        d.metadata.interpolation = vis::Interpolation::None;
        d.metadata.time.meaning = rec ? at : "the declared modes";
        d.categories = modeNames();
        std::vector<double> values;
        for (const auto& n : where.nodes) {
            double m = modeIndex(n.control.mode);
            if (rec)
                for (const auto& t : rec->nodes)
                    if (t.node == n.identity.id && !t.mode.empty())
                        m = modeIndex(t.mode.back());
            values.push_back(m);
        }
        d.frames.push_back({0.0, {vis::ValueView::own(std::move(values))}});
        d.metadata.assumptions = {"one point per node at its position (the run's moves applied)"};
        if (Status s = add("network", "points", nodeIds, std::move(d)); !s)
            return R::failure(s.message());
    }
    {
        vis::FieldDataset d;
        d.id = "network/node-kinds";
        d.name = "Nodes by kind";
        d.geometry = nodeGeometry;
        common(d.metadata, "the system's description", "", std::to_string(nodeIds.size()) + " nodes");
        d.metadata.quantity = {"node_kind", "node kind", "1"};
        d.metadata.interpolation = vis::Interpolation::None;
        d.metadata.time.meaning = "the description";
        std::vector<double> values;
        for (const auto& n : where.nodes) {
            const std::string kind(distributed::nameOf(n.kind));
            auto it = std::find(d.categories.begin(), d.categories.end(), kind);
            if (it == d.categories.end()) {
                d.categories.push_back(kind);
                it = d.categories.end() - 1;
            }
            values.push_back(static_cast<double>(it - d.categories.begin()));
        }
        d.frames.push_back({0.0, {vis::ValueView::own(std::move(values))}});
        if (Status s = add("network", "points", nodeIds, std::move(d)); !s)
            return R::failure(s.message());
    }
    if (!where.couplings.empty()) {
        Lines lines;
        std::vector<double> delay, direction, power;
        for (const auto& c : where.couplings) {
            lines.add(endOf(where, c.from), endOf(where, c.to), c.identity.id);
            double dl = std::numeric_limits<double>::quiet_NaN(), pw = 0.0;
            for (const auto& cs : sol->couplings)
                if (cs.id == c.identity.id) {
                    dl = cs.delay;
                    pw = cs.power + cs.powerReverse;
                }
            delay.push_back(std::isfinite(dl) ? dl : 0.0);
            direction.push_back(c.bidirectional ? 0.0 : 1.0);
            power.push_back(pw);
        }
        auto g = lines.geometry();
        auto lineSet = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v, std::vector<std::string> categories,
                           std::string domain, std::vector<std::string> assumptions) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = g;
            d.association = vis::Association::Cell;
            common(d.metadata, solver, result, std::to_string(where.couplings.size()) + " couplings");
            d.metadata.quantity = std::move(q);
            d.metadata.interpolation = vis::Interpolation::CellConstant;
            d.metadata.time.meaning = at;
            d.metadata.spacing = 0.0;
            d.categories = std::move(categories);
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
            d.metadata.assumptions = std::move(assumptions);
            return add(std::move(domain), "lines", lines.tuples, std::move(d));
        };
        if (Status s = lineSet("network/coupling-delay", "Physical couplings: travel time", {"travel_time", "travel time", "s"}, delay, {}, "network",
                               {"a line from the coupling's first interface to its second; the free field's length / c, a duct's length / phase speed",
                                "physical coupling only: no message travels on it"});
            !s)
            return R::failure(s.message());
        if (Status s = lineSet("network/coupling-direction", "Physical couplings: direction", {"coupling_direction", "direction", "1"}, direction,
                               {"both ways", "one way (from the first interface)"}, "network", {"the coupling's declared direction"});
            !s)
            return R::failure(s.message());
        if (Status s = lineSet("energy/coupling-power", "Power carried by each coupling", {"coupling_power", "power carried", "W"}, power, {}, "energy",
                               {"time-averaged power delivered at each end by the other (both directions added)", "physical transfer between nodes"});
            !s)
            return R::failure(s.message());
    }
    if (!where.channels.empty()) {
        Lines lines;
        std::vector<double> latency, transport, measured;
        std::vector<std::string> transports{"digital", "acoustic", "mechanical", "hybrid"};
        for (const auto& c : where.channels) {
            const Node* from = where.node(c.from);
            for (const auto& t : c.to) {
                const Node* to = where.node(t);
                if (!from || !to)
                    continue;
                lines.add(from->position, to->position, c.identity.id + " -> " + t);
                latency.push_back(c.latency ? c.latency->value : 0.0);
                transport.push_back(static_cast<double>(std::find(transports.begin(), transports.end(), std::string(distributed::nameOf(c.transport)))
                                                        - transports.begin()));
                double m = std::numeric_limits<double>::quiet_NaN();
                if (rec)
                    if (const auto it = rec->channels.find(c.identity.id); it != rec->channels.end() && it->second.delivered > 0)
                        m = it->second.meanLatency;
                measured.push_back(m);
            }
        }
        auto g = lines.geometry();
        auto lineSet = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v, std::vector<std::string> categories,
                           std::string domain, std::vector<std::string> assumptions, std::string source) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = g;
            d.association = vis::Association::Cell;
            common(d.metadata, source, result, std::to_string(lines.tuples.size()) + " source-destination links");
            d.metadata.quantity = std::move(q);
            d.metadata.interpolation = vis::Interpolation::CellConstant;
            d.metadata.time.meaning = at;
            d.categories = std::move(categories);
            // Links without a measurement are masked, never drawn as zero.
            std::vector<double> mask;
            bool any = false;
            for (double& x : v) {
                mask.push_back(std::isfinite(x) ? 1.0 : 0.0);
                any = any || !std::isfinite(x);
                if (!std::isfinite(x))
                    x = 0.0;
            }
            if (any)
                d.mask = vis::Mask{vis::ValueView::own(std::move(mask)), true, "no message was delivered on this link in the run"};
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
            d.metadata.assumptions = std::move(assumptions);
            return add(std::move(domain), "lines", lines.tuples, std::move(d));
        };
        if (Status s = lineSet("network/channel-latency", "Information channels: stated latency", {"channel_latency", "stated latency", "s"}, latency, {},
                               "network",
                               {"a line from the channel's source node to each destination node: who can tell whom (directed, source to "
                                "destination); information only, never power"},
                               "the system's description");
            !s)
            return R::failure(s.message());
        if (Status s = lineSet("network/channel-transport", "Information channels: transport", {"channel_transport", "transport", "1"}, transport, transports,
                               "network", {"digital, or wave-mediated through named physical couplings (RES-DPS-004)"}, "the system's description");
            !s)
            return R::failure(s.message());
        if (rec)
            if (Status s = lineSet("control/channel-latency", "Information channels: measured mean latency", {"message_latency", "mean message latency", "s"},
                                   measured, {}, "control", {"the mean latency of the messages delivered on the channel during the run"},
                                   "coupling.MessageNetwork (the run's protocol)");
                !s)
                return R::failure(s.message());
    }

    // --- wave field on a plane --------------------------------------------------------------------
    if (o.wave && !sol->sourcePositions.empty()) {
        const FieldPlane p = o.plane ? *o.plane : automaticPlane(where);
        vis::StructuredGrid grid;
        grid.origin = p.origin;
        // A structured grid's axes are its whole edges (point(i) = origin + axisU i / (nu - 1)): divided by the
        // number of cells, the plane was drawn - and its pressure computed - over a fortieth of its size at its
        // corner, where Demonstration U showed nothing (REQ-AUTO-20261206-006).
        grid.axisU = p.u;
        grid.axisV = p.v;
        grid.axisW = Vec3::Zero();
        grid.nu = p.nu;
        grid.nv = p.nv;
        grid.nw = 1;
        vis::Geometry g = vis::Geometry::ofGrid(grid);
        for (const auto& r : where.regions) {
            vis::Feature f;
            f.kind = vis::FeatureKind::Outline;
            f.id = r.id;
            f.label = r.name.empty() ? r.id : r.name;
            f.description = "the objective region " + r.id;
            const Vec3 a = r.min, b = r.max;
            const Vec3 c[8] = {{a.x(), a.y(), a.z()}, {b.x(), a.y(), a.z()}, {b.x(), b.y(), a.z()}, {a.x(), b.y(), a.z()},
                               {a.x(), a.y(), b.z()}, {b.x(), a.y(), b.z()}, {b.x(), b.y(), b.z()}, {a.x(), b.y(), b.z()}};
            const int e[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
            for (const auto& ed : e)
                f.segments.push_back({c[ed[0]], c[ed[1]]});
            g.features.push_back(f);
        }
        const auto geometry = std::make_shared<const vis::Geometry>(std::move(g));
        const size_t N = grid.pointCount();
        const double lambda = sol->medium.soundSpeed / sol->frequency;
        std::vector<Complex> pc(N), vx(N), vy(N), vz(N), sc(N);
        std::vector<double> ix(N), iy(N), iz(N), inter(N), mask(N, 1.0);
        // The passive radiating apertures: those whose port has no input.
        std::vector<bool> passive(sol->sourcePositions.size(), false);
        for (size_t r = 0; r < sol->sourcePositions.size(); ++r)
            for (const auto& port : sol->ports)
                if (port.radiating && (port.position - sol->sourcePositions[r]).norm() < 1e-12 && std::abs(port.inputFlow) == 0.0)
                    passive[r] = true;
        NetworkSolution scattered;
        scattered.medium = sol->medium;
        scattered.frequency = sol->frequency;
        scattered.attenuation = sol->attenuation;
        for (size_t r = 0; r < sol->sourcePositions.size(); ++r)
            if (passive[r]) {
                scattered.sourcePositions.push_back(sol->sourcePositions[r]);
                scattered.sourceFlows.push_back(sol->sourceFlows[r]);
            }
        bool masked = false, interferenceMasked = false;
        std::vector<double> interferenceMask(N, 1.0);
        for (int b = 0; b < p.nv; ++b)
            for (int a = 0; a < p.nu; ++a) {
                const size_t i = grid.index(a, b, 0);
                const Vec3 x = grid.point(a, b, 0);
                double nearest = std::numeric_limits<double>::infinity();
                for (const auto& sp : sol->sourcePositions)
                    nearest = std::min(nearest, (x - sp).norm());
                if (nearest < 0.02 * lambda) {
                    mask[i] = 0.0;
                    masked = true;
                    continue;
                }
                const Complex pp = fieldAt(*sol, x);
                const Eigen::Vector3cd v = particleVelocityAt(*sol, x);
                pc[i] = pp;
                vx[i] = v.x();
                vy[i] = v.y();
                vz[i] = v.z();
                ix[i] = 0.5 * (pp * std::conj(v.x())).real();
                iy[i] = 0.5 * (pp * std::conj(v.y())).real();
                iz[i] = 0.5 * (pp * std::conj(v.z())).real();
                const auto parts = fieldByInput(*sol, x);
                double incoherent = 0.0;
                Complex coherent = 0.0;
                for (const Complex& c : parts) {
                    incoherent += std::norm(c);
                    coherent += c;
                }
                if (incoherent > 0.0) {
                    inter[i] = std::norm(coherent) / incoherent;
                } else {
                    interferenceMask[i] = 0.0;
                    interferenceMasked = true;
                }
                sc[i] = scattered.sourcePositions.empty() ? Complex(0.0) : fieldAt(scattered, x);
            }
        const std::string res = std::to_string(p.nu) + " x " + std::to_string(p.nv) + " samples on a plane";
        auto field = [&](std::string id, std::string name, vis::QuantityInfo q, vis::ComponentLayout layout, bool complex,
                         std::vector<vis::ValueView> components, std::vector<std::string> assumptions, bool harmonic, std::string presentation,
                         const std::vector<double>* ownMask = nullptr, bool ownMasked = false, std::string maskReason = {}) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = geometry;
            d.layout = std::move(layout);
            d.complex = complex;
            common(d.metadata, solver, result, res);
            d.metadata.quantity = std::move(q);
            d.metadata.spacing = geometry->characteristicSpacing();
            if (harmonic) {
                d.metadata.time.kind = vis::TimeKind::Harmonic;
                d.metadata.time.frequencyHz = sol->frequency;
                d.metadata.time.phaseConvention = kConvention;
                d.metadata.time.amplitude = "peak";
            } else {
                d.metadata.time.meaning = "time-averaged over a period of the steady state";
            }
            d.frames.push_back({0.0, std::move(components)});
            const std::vector<double>& m = ownMask ? *ownMask : mask;
            if (ownMask ? ownMasked : masked)
                d.mask = vis::Mask{vis::ValueView::own(m), true,
                                   maskReason.empty() ? "within 2 % of a wavelength of an aperture: the compact-monopole field is singular there"
                                                      : maskReason};
            d.metadata.assumptions = std::move(assumptions);
            return add("wave", std::move(presentation), {}, std::move(d));
        };
        const std::vector<std::string> base{"the field of the solved network: every radiating aperture a compact monopole with its solved flow "
                                            "(multiple scattering between the nodes included)",
                                            "a homogeneous free medium: walls and obstacles do not reflect (not modelled)", "drive: " + o.driveDescription};
        if (Status s = field("wave/pressure", "Acoustic pressure", {"acoustic_pressure", "acoustic pressure", "Pa"}, vis::ComponentLayout::scalar(), true,
                             {vis::ValueView::own(std::move(pc))}, base, true, "plane");
            !s)
            return R::failure(s.message());
        // One colour scale for the pressure whatever the drive (REQ-AUTO-20261206-006): its top is the pressure the
        // cooperating actuators make together at the coordination target, each at its maximum and phased to add there
        // (the coherent optimum: the sum over the inputs of |H| times the maximum). A coordinated focus reaches it;
        // independent operation shows how far below it stays. Scaled to its own values, the field's top was the cells
        // next to the apertures, where it grows as 1/r, and a focus two metres away was not seen. Those cells saturate.
        if (where.coordination) {
            const std::string target = pressureOutputOf(where, where.coordination->target);
            int row = -1;
            for (size_t r = 0; r < sol->outputs.size(); ++r)
                if (sol->outputs[r].id == target)
                    row = static_cast<int>(r);
            if (row >= 0)
                if (auto focus = networkDrive(where, sol->frequency, "focused", o.network); focus.ok()) {
                    Complex atTarget = 0.0;
                    for (size_t k = 0; k < sol->inputs.size(); ++k)
                        if (const auto d = focus.value().drive.find(sol->inputs[k].id); d != focus.value().drive.end())
                            atTarget += sol->H(row, static_cast<int>(k)) * d->second;
                    if (std::abs(atTarget) > 0.0) {
                        scene.items.back().colorTop = std::abs(atTarget);
                        scene.items.back().colorTopMeaning = "the pressure the cooperating actuators make together at " + target +
                                                             " at their maxima, phased to add there (the coherent optimum); the same for every "
                                                             "drive, the cells next to the apertures above it";
                    }
                }
        }
        std::vector<std::string> vel = base;
        vel.push_back("v = -grad p / (j omega rho) of each monopole (linear, inviscid)");
        if (Status s = field("wave/particle-velocity", "Particle velocity", {"particle_velocity", "particle velocity", "m/s"}, vis::ComponentLayout::vector(), true,
                             {vis::ValueView::own(std::move(vx)), vis::ValueView::own(std::move(vy)), vis::ValueView::own(std::move(vz))},
                             vel, true, "vectors");
            !s)
            return R::failure(s.message());
        std::vector<std::string> inten = vel;
        inten.push_back("I = 1/2 Re(p v*): the time-averaged acoustic intensity (energy propagation)");
        if (Status s = field("wave/intensity", "Acoustic intensity", {"acoustic_intensity", "acoustic intensity", "W/m^2"}, vis::ComponentLayout::vector(), false,
                             {vis::ValueView::own(std::move(ix)), vis::ValueView::own(std::move(iy)), vis::ValueView::own(std::move(iz))}, inten, false,
                             "vectors");
            !s)
            return R::failure(s.message());
        std::vector<std::string> in = base;
        in.push_back("|sum of the inputs' fields|^2 / sum of their |field|^2: above 1 the inputs add constructively, below 1 destructively");
        for (size_t i = 0; i < N; ++i)
            if (mask[i] == 0.0)
                interferenceMask[i] = 0.0;
        if (Status s = field("wave/interference", "Interference of the inputs", {"interference_ratio", "coherent over incoherent intensity", "1"},
                             vis::ComponentLayout::scalar(), false, {vis::ValueView::own(std::move(inter))}, in, false, "plane", &interferenceMask,
                             masked || interferenceMasked, "no input reaches this point, or within 2 % of a wavelength of an aperture");
            !s)
            return R::failure(s.message());
        if (!scattered.sourcePositions.empty()) {
            std::vector<std::string> scatterNotes = base;
            scatterNotes.push_back("the radiation of the passive (undriven) apertures: what the nodes scatter, with their mutual interaction");
            if (Status s = field("wave/scattered", "Field scattered by the passive nodes", {"scattered_pressure", "scattered pressure", "Pa"},
                                 vis::ComponentLayout::scalar(), true, {vis::ValueView::own(std::move(sc))}, scatterNotes, true, "plane");
                !s)
                return R::failure(s.message());
        } else {
            scene.notes.push_back("no passive radiating aperture: nothing is scattered by the nodes (and walls are not modelled)");
        }
    }

    // --- material state ---------------------------------------------------------------------------
    {
        auto points = std::make_shared<std::vector<Vec3>>();
        std::vector<std::string> ports;
        std::vector<double> modulus, loss, stiffness, voltage;
        for (const auto& p : sol->ports)
            if (!p.material.empty()) {
                points->push_back(p.position);
                ports.push_back(p.id);
                modulus.push_back(p.modulus.real());
                loss.push_back(p.lossFactor);
                stiffness.push_back(p.layerStiffness);
                voltage.push_back(p.layerVoltage);
            }
        if (!ports.empty()) {
            const auto g = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(points));
            auto set = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v, std::string what) -> Status {
                vis::FieldDataset d;
                d.id = std::move(id);
                d.name = std::move(name);
                d.geometry = g;
                common(d.metadata, solver + " with coupling.evaluateMechanism (piezoelectric.shunt-stiffness)", result,
                       std::to_string(ports.size()) + " material ports");
                d.metadata.quantity = std::move(q);
                d.metadata.interpolation = vis::Interpolation::None;
                d.metadata.time.meaning = at;
                d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
                d.metadata.assumptions = {std::move(what), "a lumped strip in the 31 mode at each port: no spatial distribution and no orientation"};
                return add("material", "points", ports, std::move(d));
            };
            if (Status s = set("material/modulus", "Layer modulus (real part of Y_eff)", {"effective_modulus", "effective modulus", "Pa"}, modulus,
                               "Re(Y_eff) of the layer at its actual shunt (the constitutive response)");
                !s)
                return R::failure(s.message());
            if (Status s = set("material/loss-factor", "Layer loss factor", {"loss_factor", "loss factor", "1"}, loss, "Im / Re of the layer's modulus"); !s)
                return R::failure(s.message());
            if (Status s = set("material/layer-stiffness", "Layer stiffness", {"layer_stiffness", "layer stiffness", "N/m"}, stiffness,
                               "Re(Y_eff) w t / L of the strip");
                !s)
                return R::failure(s.message());
            if (Status s = set("material/layer-voltage", "Voltage across the electrodes", {"layer_voltage", "voltage amplitude", "V"}, voltage,
                               "the control field's source: the amplitude across the electrodes in the solved state");
                !s)
                return R::failure(s.message());
            scene.notes.push_back("material ports are lumped strips: anisotropy and orientation are not defined for them and are not drawn");
        } else {
            scene.notes.push_back("no field-programmable material port: no material state to show");
        }
        if (o.switching) {
            MaterialObjective objective;
            const std::string target = system.coordination ? system.coordination->target : std::string();
            for (const auto& n : system.nodes)
                if (n.identity.id == target)
                    for (const auto& sd : n.control.sensors)
                        if (sd.quantity == "pressure")
                            objective.output = target + "/" + sd.id;
            if (objective.output.empty())
                objective.kind = "shunt-power";
            auto h = switchingHistory(system, o.switching->port, o.switching->from, o.switching->to, o.switching->duration, o.switching->samples, o.frequencyHz,
                                      o.drive, o.network, objective);
            if (!h)
                return R::failure(h.message());
            vis::SampledAxis axis;
            axis.quantity = {"time", "time since the command", "s"};
            std::vector<double> times, mod, obj;
            for (const auto& sample : h.value()) {
                times.push_back(sample.time);
                mod.push_back(sample.modulus.real());
                obj.push_back(sample.objective);
            }
            axis.count = times.size();
            axis.values = vis::ValueView::own(std::move(times));
            const auto g = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(axis));
            auto series = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v) -> Status {
                vis::FieldDataset d;
                d.id = std::move(id);
                d.name = std::move(name);
                d.geometry = g;
                common(d.metadata, "coupling.switchingHistory (the material's transition law)", "", std::to_string(axis.count) + " samples");
                d.metadata.quantity = std::move(q);
                d.metadata.time.meaning = "the transition of " + o.switching->port + " from " + o.switching->from.kind + " to " + o.switching->to.kind;
                d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
                return add("material", "plot", {o.switching->port}, std::move(d));
            };
            if (Status s = series("material/switching-modulus", "Modulus along the transition", {"effective_modulus", "effective modulus", "Pa"}, mod); !s)
                return R::failure(s.message());
            if (Status s = series("material/switching-objective", "Network objective along the transition",
                                  {"network_objective", "network objective", objective.unit()}, obj);
                !s)
                return R::failure(s.message());
        }
    }

    // --- distributed control: series on the run's time axis ---------------------------------------
    if (rec && rec->time.size() >= 2) {
        vis::SampledAxis axis;
        axis.quantity = {"time", "simulated time of the run", "s"};
        axis.count = rec->time.size();
        axis.values = vis::ValueView::own(std::vector<double>(rec->time));
        const auto g = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(axis));
        auto series = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v, std::vector<std::string> tuples,
                          std::vector<std::string> categories = {}) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = g;
            common(d.metadata, "coupling.CoordinationEngine (" + rec->architecture + ")", result, std::to_string(axis.count) + " epochs of " + fmt(rec->epoch) + " s");
            d.metadata.quantity = std::move(q);
            d.metadata.time.meaning = "a record over the run on its simulated-time axis (shared by every control series)";
            d.categories = std::move(categories);
            if (!d.categories.empty())
                d.metadata.interpolation = vis::Interpolation::Nearest;
            std::vector<double> mask;
            bool any = false;
            for (double& x : v) {
                mask.push_back(std::isfinite(x) ? 1.0 : 0.0);
                any = any || !std::isfinite(x);
                if (!std::isfinite(x))
                    x = 0.0;
            }
            if (any)
                d.mask = vis::Mask{vis::ValueView::own(std::move(mask)), true, "no value in this epoch (no reading, no report, or a pilot slot)"};
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
            return add("control", "plot", std::move(tuples), std::move(d));
        };
        const std::string target = system.coordination ? system.coordination->target : std::string();
        std::vector<double> eff;
        for (size_t i = 0; i < rec->time.size(); ++i)
            eff.push_back(rec->pilot[i] || !(rec->optimum[i] > 0.0) ? std::numeric_limits<double>::quiet_NaN()
                                                                       : std::pow(rec->targetTrue[i] / rec->optimum[i], 2));
        if (Status s = series("control/target-true", "Target pressure (true)", {"target_pressure", "true pressure at the target", "Pa"}, rec->targetTrue, {target}); !s)
            return R::failure(s.message());
        if (Status s = series("control/target-reported", "Target pressure (last report)", {"reported_pressure", "reported pressure at the target", "Pa"},
                              rec->targetReported, {target});
            !s)
            return R::failure(s.message());
        if (Status s = series("control/target-optimum", "Coherent optimum at the target", {"optimum_pressure", "optimum pressure", "Pa"}, rec->optimum, {target}); !s)
            return R::failure(s.message());
        if (Status s = series("control/efficiency", "Objective convergence (true / optimum)^2", {"focusing_efficiency", "efficiency", "1"}, eff, {target}); !s)
            return R::failure(s.message());
        // The synchronization error of each clock: its offset from the mean offset of all.
        std::vector<double> mean(rec->time.size(), 0.0);
        for (const auto& t : rec->nodes)
            for (size_t i = 0; i < t.clockOffset.size(); ++i)
                mean[i] += t.clockOffset[i] / static_cast<double>(rec->nodes.size());
        for (const auto& t : rec->nodes) {
            std::vector<double> sync, modesV;
            for (size_t i = 0; i < t.clockOffset.size(); ++i) {
                sync.push_back(t.clockOffset[i] - mean[i]);
                modesV.push_back(modeIndex(t.mode[i]));
            }
            if (Status s = series("control/synchronization-error:" + t.node, t.node + ": clock offset from the network's mean",
                                  {"synchronization_error", "synchronization error", "s"}, sync, {t.node});
                !s)
                return R::failure(s.message());
            if (Status s = series("control/mode:" + t.node, t.node + ": operating mode", {"operating_mode", "operating mode", "1"}, modesV, {t.node}, modeNames()); !s)
                return R::failure(s.message());
            const bool sensed = std::any_of(t.truePressure.begin(), t.truePressure.end(), [](Complex c) { return std::isfinite(c.real()); });
            if (sensed) {
                std::vector<double> tr, me, es;
                for (size_t i = 0; i < t.truePressure.size(); ++i) {
                    tr.push_back(std::abs(t.truePressure[i]));
                    me.push_back(std::isfinite(t.measured[i].real()) ? std::abs(t.measured[i]) : std::numeric_limits<double>::quiet_NaN());
                    es.push_back(std::isfinite(t.estimated[i].real()) ? std::abs(t.estimated[i]) : std::numeric_limits<double>::quiet_NaN());
                }
                if (Status s = series("control/true:" + t.node, t.node + ": |p| true", {"true_pressure", "true pressure magnitude", "Pa"}, tr, {t.node}); !s)
                    return R::failure(s.message());
                if (Status s = series("control/measured:" + t.node, t.node + ": |p| measured", {"measured_pressure", "measured pressure magnitude", "Pa"}, me, {t.node}); !s)
                    return R::failure(s.message());
                if (Status s = series("control/estimate:" + t.node, t.node + ": |p| estimated", {"estimated_pressure", "estimated pressure magnitude", "Pa"}, es, {t.node});
                    !s)
                    return R::failure(s.message());
            }
            const bool drives = std::any_of(t.command.begin(), t.command.end(), [](Complex c) { return std::isfinite(c.real()); });
            if (drives) {
                std::vector<double> ph, mag;
                for (const Complex& c : t.applied) {
                    ph.push_back(std::isfinite(c.real()) && std::abs(c) > 0.0 ? std::arg(c) : std::numeric_limits<double>::quiet_NaN());
                    mag.push_back(std::isfinite(c.real()) ? std::abs(c) : std::numeric_limits<double>::quiet_NaN());
                }
                if (Status s = series("control/output-phase:" + t.node, t.node + ": actuator phase (local control output)", {"actuator_phase", "actuator phase", "rad"},
                                      ph, {t.node});
                    !s)
                    return R::failure(s.message());
                if (Status s = series("control/output-magnitude:" + t.node, t.node + ": actuator output", {"actuator_output", "actuator output", "m^3/s"}, mag,
                                      {t.node});
                    !s)
                    return R::failure(s.message());
            }
        }
    }

    // --- energy ---------------------------------------------------------------------------------------
    {
        std::vector<double> injected(where.nodes.size(), 0.0), radiated(where.nodes.size(), 0.0), absorbed(where.nodes.size(), 0.0);
        for (const auto& p : sol->ports)
            for (size_t i = 0; i < where.nodes.size(); ++i)
                if (where.nodes[i].identity.id == p.node) {
                    injected[i] += p.injected;
                    radiated[i] += p.radiated;
                    absorbed[i] += p.absorbed;
                }
        auto set = [&](std::string id, std::string name, vis::QuantityInfo q, std::vector<double> v, std::string what) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = nodeGeometry;
            common(d.metadata, solver, result, std::to_string(nodeIds.size()) + " nodes");
            d.metadata.quantity = std::move(q);
            d.metadata.interpolation = vis::Interpolation::None;
            d.metadata.time.meaning = "time-averaged over a period of " + at;
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
            d.metadata.assumptions = {std::move(what)};
            return add("energy", "points", nodeIds, std::move(d));
        };
        if (Status s = set("energy/injected", "Power each node's actuators inject", {"injected_power", "injected power", "W"}, injected,
                           "the actuators' power into the network (control input)");
            !s)
            return R::failure(s.message());
        if (Status s = set("energy/radiated", "Power each node radiates into the medium", {"radiated_power", "radiated power", "W"}, radiated,
                           "negative: the node takes power from the medium");
            !s)
            return R::failure(s.message());
        if (Status s = set("energy/absorbed", "Power each node's devices absorb", {"absorbed_power", "absorbed power", "W"}, absorbed,
                           "dissipated or harvested in the ports' devices and shunts");
            !s)
            return R::failure(s.message());
        NetworkLedgerOptions lo;
        lo.useful = o.useful;
        lo.communicationPower = o.communicationPower;
        const accounting::Ledger ledger = networkLedger(*sol, lo);
        accounting::AccountingSystem network;
        network.id = "network";
        network.name = "the network (its nodes and the medium)";
        network.kind = accounting::SystemKind::ControlVolume;
        for (const auto& e : ledger.entities)
            if (e.kind == accounting::EntityKind::Body || e.kind == accounting::EntityKind::Field)
                network.members.push_back(e.id);
        const accounting::Report report = accounting::evaluate(ledger, network, accounting::Tolerances{});
        auto pathway = vis::energyPathway(report.toJson());
        if (pathway) {
            scene.pathway = pathway.take();
            scene.pathway.notes.push_back("control and coordination overhead is booked outside the physical balance (RES-DPS-031)");
        } else {
            scene.notes.push_back("no energy pathway: " + pathway.message());
        }
    }
    scene.notes.push_back("physical couplings (W, s of travel) and information channels (s of latency, messages) are separate datasets; neither is drawn "
                          "in the other's terms");
    return scene;
}

}  // namespace resonant::coupling
