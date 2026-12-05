// The full-wave model of a Helmholtz-resonator network (REQ-CHAT-20261128-152, RES-PHC-048..050, ADR-000259).
#include "coupling/ComputingFullWave.h"

#include "compute/Compute.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingExperiment.h"
#include "fdtd/FdtdRun.h"
#include "fdtd/FdtdSetup.h"
#include "foundation/Time.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

double num(const json& p, const char* name, double fallback = 0.0)
{
    if (!p.is_object() || !p.contains(name))
        return fallback;
    const json& v = p[name];
    if (v.is_number())
        return v.get<double>();
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return fallback;
}

json vec(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Vec3 vecOf(const json& j)
{
    return Vec3(j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>());
}

// The distance of point p from the segment a-b, and the position along it in [0, 1] (outside: <0 or >1).
std::pair<double, double> segmentDistance(const Vec3& p, const Vec3& a, const Vec3& b)
{
    const Vec3 u = b - a;
    const double t = (p - a).dot(u) / u.squaredNorm();
    return {(p - (a + t * u)).norm(), t};
}

}  // namespace

const FullWaveLayout::Cavity* FullWaveLayout::cavity(const std::string& node) const
{
    for (const auto& c : cavities)
        if (c.node == node)
            return &c;
    return nullptr;
}

json FullWaveLayout::toJson() const
{
    json cs = json::array(), ts = json::array();
    for (const auto& c : cavities)
        cs.push_back({{"node", c.node}, {"open", c.open}, {"axis", {c.x, c.y}}, {"radius", c.radius}, {"zTop", c.zTop}, {"zBottom", c.zBottom},
                      {"neckRadius", c.neckRadius}, {"neckLength", c.neckLength}, {"shape", c.fromVolume ? "a cylinder holding the declared volume" : "the design's"}});
    for (const auto& t : tubes) {
        json e = {{"coupling", t.coupling}, {"from", t.from}, {"to", t.to}, {"start", vec(t.start)}, {"end", vec(t.end)}, {"radius", t.radius},
                  {"gap", t.gap}, {"kind", t.piston ? "piston" : "neck"}};
        if (t.piston)
            e["pistonAt"] = vec(t.pistonAt);
        ts.push_back(e);
    }
    return {{"device", device}, {"cavities", cs}, {"necks", ts}, {"zCouplings", zCouplings}, {"lower", vec(lower)}, {"upper", vec(upper)},
            {"frame", "x, y across the baffle, z out of it; the baffle face is z = 0, the network lies below it"}};
}

// --- the layout -----------------------------------------------------------------------------------

Result<FullWaveLayout> layoutHelmholtzNetwork(const computing::PhysicalComputingDesign& source, std::string_view deviceId)
{
    using R = Result<FullWaveLayout>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto* dev = normalized.value().device(deviceId);
    if (!dev)
        return R::failure("the design has no device '" + std::string(deviceId) + "'");
    if (dev->backend != "acoustic.helmholtz-network")
        return R::failure("a full-wave layout is made for a Helmholtz-resonator network, not for the " + dev->backend + " backend");
    FullWaveLayout out;
    out.device = dev->identity.id;
    std::map<std::string, FullWaveLayout::Cavity> cav;
    std::vector<std::string> order;
    std::map<std::string, double> volumeOnly;  // acoustic cavities: shaped once the open cavities' depth is known
    for (const auto& n : dev->network.nodes) {
        if (n.kind == "acoustic-cavity") {
            const double v = num(n.parameters, "volume");
            if (!(v > 0.0))
                return R::failure("'" + n.id + "' needs a volume");
            FullWaveLayout::Cavity c;
            c.node = n.id;
            c.fromVolume = true;
            cav[n.id] = c;
            volumeOnly[n.id] = v;
            order.push_back(n.id);
            continue;
        }
        if (n.kind != "helmholtz-resonator")
            return R::failure("'" + n.id + "' is a " + n.kind + ": only cylindrical Helmholtz resonators and acoustic cavities have a shape to lay out");
        FullWaveLayout::Cavity c;
        c.node = n.id;
        c.radius = num(n.parameters, "cavityRadius");
        const double length = num(n.parameters, "cavityLength");
        c.open = n.parameters.value("opening", std::string("outside")) == "outside";
        c.neckRadius = num(n.parameters, "neckRadius");
        c.neckLength = num(n.parameters, "neckLength");
        if (!(c.radius > 0.0) || !(length > 0.0))
            return R::failure("'" + n.id + "' needs a cavity radius and length");
        if (c.open && (!n.parameters.value("flanged", true)))
            return R::failure("'" + n.id + "' has an unflanged mouth: the layout puts every mouth in a baffle (flanged)");
        c.zTop = c.open ? -c.neckLength : 0.0;
        c.zBottom = c.zTop - length;
        cav[n.id] = c;
        order.push_back(n.id);
    }
    // The couplings must form a tree over the cavities.
    std::map<std::string, std::vector<const computing::PhysicalCoupling*>> adjacent;
    size_t edges = 0;
    for (const auto& k : dev->network.couplings) {
        if (k.kind == "abstract")
            continue;
        if (k.kind != "acoustic-neck" && k.kind != "acoustic-piston")
            return R::failure("'" + k.id + "' is a " + k.kind + ": the layout joins cavities by necks and pistons only");
        if (k.to.empty())
            return R::failure("'" + k.id + "' opens to the outside: the layout's mouths are the resonators' own necks");
        adjacent[k.from].push_back(&k);
        adjacent[k.to].push_back(&k);
        ++edges;
    }
    if (edges + 1 != order.size())
        return R::failure("the necks and pistons do not form a tree over the cavities (" + std::to_string(edges) + " couplings, " +
                          std::to_string(order.size()) + " cavities): a loop cannot be laid out in a plane by this method");
    // The depth every open cavity covers: the coupling depth is its middle, and a cavity given by its volume fills it.
    double top = 0.0, bottom = -1e9;
    bool anyOpen = false;
    for (const auto& id : order)
        if (cav[id].open) {
            anyOpen = true;
            top = std::min(top, cav[id].zTop);
            bottom = std::max(bottom, cav[id].zBottom);
        }
    if (!anyOpen)
        return R::failure("no resonator opens to the outside: there is nothing to drive");
    if (!(top > bottom))
        return R::failure("the open cavities share no depth where the coupling necks could join them");
    for (const auto& [id, v] : volumeOnly) {
        cav[id].zTop = top;
        cav[id].zBottom = bottom;
        cav[id].radius = std::sqrt(v / (kPi * (top - bottom)));
    }
    // The wall-to-wall length a coupling is given: a neck's length, a piston's bore.
    const auto gapOf = [](const computing::PhysicalCoupling& k) {
        const double L = num(k.parameters, "length");
        return k.kind == "acoustic-piston" ? (L > 0.0 ? L : kPistonBore) : L;
    };
    std::string root;
    for (const auto& id : order)
        if (cav[id].open) {
            root = id;
            break;
        }
    if (root.empty())
        return R::failure("no resonator opens to the outside: there is nothing to drive");
    std::set<std::string> placed = {root};
    cav[root].x = cav[root].y = 0.0;
    std::deque<std::string> queue = {root};
    std::vector<std::pair<const computing::PhysicalCoupling*, std::pair<std::string, std::string>>> joined;
    const std::vector<Vec3> directions = {Vec3::UnitX(), -Vec3::UnitY(), Vec3::UnitY(), -Vec3::UnitX()};
    while (!queue.empty()) {
        const std::string at = queue.front();
        queue.pop_front();
        for (const auto* k : adjacent[at]) {
            const std::string other = k->from == at ? k->to : k->from;
            if (placed.count(other))
                continue;
            const double L = gapOf(*k), a = num(k->parameters, "radius");
            if (!(L > 0.0) || !(a > 0.0))
                return R::failure("'" + k->id + "' needs a radius and a length");
            if (k->kind == "acoustic-piston" && (!(a < cav[at].radius) || !(a < cav[other].radius)))
                return R::failure("'" + k->id + "': a piston is narrower than the cavities it sits between");
            bool done = false;
            for (const Vec3& u : directions) {
                const double dist = cav[at].radius + L + cav[other].radius;
                const double x = cav[at].x + dist * u.x(), y = cav[at].y + dist * u.y();
                bool clear = true;
                for (const auto& p : placed)
                    if (std::hypot(cav[p].x - x, cav[p].y - y) < cav[p].radius + cav[other].radius + 2.0 * a - 1e-12 && p != at)
                        clear = false;
                if (!clear)
                    continue;
                cav[other].x = x;
                cav[other].y = y;
                placed.insert(other);
                queue.push_back(other);
                joined.push_back({k, {at, other}});
                done = true;
                break;
            }
            if (!done)
                return R::failure("no free direction to place '" + other + "' next to '" + at + "'");
        }
    }
    if (placed.size() != order.size())
        return R::failure("the necks do not join every cavity");
    // One depth for the coupling necks: the middle of the depths every open cavity covers; the closed cavities are centred on it.
    out.zCouplings = 0.5 * (top + bottom);
    for (const auto& id : order)
        if (!cav[id].open && !cav[id].fromVolume) {
            const double length = cav[id].zTop - cav[id].zBottom;
            cav[id].zTop = out.zCouplings + 0.5 * length;
            cav[id].zBottom = out.zCouplings - 0.5 * length;
            if (cav[id].zTop > -1e-3)
                return R::failure("'" + id + "' would reach the baffle at the coupling depth");
        }
    for (const auto& [k, ends] : joined) {
        FullWaveLayout::Tube t;
        t.coupling = k->id;
        t.from = k->from;
        t.to = k->to;
        t.radius = num(k->parameters, "radius");
        t.gap = gapOf(*k);
        t.piston = k->kind == "acoustic-piston";
        const auto& a = cav[k->from];
        const auto& b = cav[k->to];
        t.start = Vec3(a.x, a.y, out.zCouplings);
        t.end = Vec3(b.x, b.y, out.zCouplings);
        if (t.piston) {
            const Vec3 u = (t.end - t.start).normalized();
            t.pistonAt = t.start + u * (a.radius + 0.5 * t.gap);
        }
        for (const auto* c : {&a, &b})
            if (out.zCouplings + t.radius > c->zTop || out.zCouplings - t.radius < c->zBottom)
                return R::failure("'" + k->id + "' does not fit within the depth of '" + c->node + "'");
        out.tubes.push_back(t);
    }
    out.lower = Vec3(1e9, 1e9, 1e9);
    out.upper = Vec3(-1e9, -1e9, 0.0);
    for (const auto& id : order) {
        const auto& c = cav[id];
        out.cavities.push_back(c);
        out.lower = out.lower.cwiseMin(Vec3(c.x - c.radius, c.y - c.radius, c.zBottom));
        out.upper = out.upper.cwiseMax(Vec3(c.x + c.radius, c.y + c.radius, 0.0));
    }
    return out;
}

// --- base64 -------------------------------------------------------------------------------------------

std::string toBase64(const std::vector<std::uint8_t>& b)
{
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((b.size() + 2) / 3 * 4);
    for (size_t i = 0; i < b.size(); i += 3) {
        const unsigned v = (unsigned(b[i]) << 16) | (i + 1 < b.size() ? unsigned(b[i + 1]) << 8 : 0u) | (i + 2 < b.size() ? unsigned(b[i + 2]) : 0u);
        out.push_back(t[(v >> 18) & 63]);
        out.push_back(t[(v >> 12) & 63]);
        out.push_back(i + 1 < b.size() ? t[(v >> 6) & 63] : '=');
        out.push_back(i + 2 < b.size() ? t[v & 63] : '=');
    }
    return out;
}

Result<std::vector<std::uint8_t>> fromBase64(const std::string& s)
{
    using R = Result<std::vector<std::uint8_t>>;
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z')
            return c - 'A';
        if (c >= 'a' && c <= 'z')
            return c - 'a' + 26;
        if (c >= '0' && c <= '9')
            return c - '0' + 52;
        if (c == '+')
            return 62;
        if (c == '/')
            return 63;
        return -1;
    };
    if (s.size() % 4 != 0)
        return R::failure("base64 text has a length that is not a multiple of four");
    std::vector<std::uint8_t> out;
    out.reserve(s.size() / 4 * 3);
    for (size_t i = 0; i < s.size(); i += 4) {
        int v[4];
        for (int k = 0; k < 4; ++k) {
            v[k] = s[i + k] == '=' ? 0 : val(s[i + k]);
            if (v[k] < 0)
                return R::failure("base64 text holds a character outside its alphabet");
        }
        const unsigned w = (unsigned(v[0]) << 18) | (unsigned(v[1]) << 12) | (unsigned(v[2]) << 6) | unsigned(v[3]);
        out.push_back(static_cast<std::uint8_t>((w >> 16) & 255));
        if (s[i + 2] != '=')
            out.push_back(static_cast<std::uint8_t>((w >> 8) & 255));
        if (s[i + 3] != '=')
            out.push_back(static_cast<std::uint8_t>(w & 255));
    }
    return out;
}

// --- the run ------------------------------------------------------------------------------------------

Result<json> runHelmholtzFullWave(const computing::PhysicalComputingDesign& source, const FullWaveOptions& o, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    const auto* cfg = d.configuration(o.configuration);
    if (!cfg)
        return R::failure("the design has no configuration '" + o.configuration + "'");
    const auto* dev = d.device(cfg->device);
    auto layout = layoutHelmholtzNetwork(d, cfg->device);
    if (!layout)
        return R::failure(layout.message());
    const FullWaveLayout& lay = layout.value();
    if (!(o.cellSize > 0.0) || !(o.duration > 0.0) || o.frames < 0 || o.frameStride < 1)
        return R::failure("a full-wave run needs a positive cell size and duration, and a frame stride of at least one");
    // The configuration: its cavities as the layout's, its necks open, plugged or sleeved.
    for (const auto& n : dev->network.nodes) {
        const json now = computing::effectiveNodeParameters(*dev, *cfg, n.id), was = n.parameters;
        for (const char* key : {"cavityRadius", "cavityLength", "neckRadius", "neckLength", "volume"})
            if (std::abs(num(now, key) - num(was, key)) > 1e-12)
                return R::failure("the configuration changes '" + n.id + "'s " + key + ": the full-wave geometry keeps the device's cavities");
    }
    struct Bore {
        std::string coupling;
        Vec3 a, b;
        double radius = 0.0;
        bool sleeve = false;  // a rigid wall around a protruding length
        double wall = 0.0;
        const FullWaveLayout::Tube* piston = nullptr;  // a piston's bore: the disk at its middle
        double mass = 0.0, stiffness = 0.0, damping = 0.0;
    };
    std::vector<Bore> bores;
    json necks = json::array();
    for (const auto& t : lay.tubes) {
        if (!computing::couplingActive(*cfg, t.coupling)) {
            necks.push_back({{"coupling", t.coupling}, {"state", "plugged"},
                             {"note", std::string("disabled in the configuration: the ") + (t.piston ? "piston's bore" : "neck") + " is closed (rigid)"}});
            continue;
        }
        const json p = computing::effectiveCouplingParameters(*dev, *cfg, t.coupling);
        if (t.piston) {
            // The piston as the configuration gives it: a programmed stiffness is in place (resolved before the run).
            Bore b{t.coupling, t.start, t.end, num(p, "radius"), false, 0.0, &t, num(p, "mass"), num(p, "stiffness"), num(p, "damping")};
            if (std::abs(b.radius - t.radius) > 1e-12)
                return R::failure("the configuration changes the piston '" + t.coupling + "'s radius: the full-wave geometry keeps the device's bores");
            if (!(b.mass > 0.0))
                return R::failure("the piston '" + t.coupling + "' needs a mass");
            if (t.gap < 3.0 * o.cellSize - 1e-12)
                return R::failure("the piston '" + t.coupling + "'s bore (" + std::to_string(t.gap * 1e3) +
                                  " mm) is shorter than three cells: the piston needs a cell of air on each side; use smaller cells");
            bores.push_back(b);
            necks.push_back({{"coupling", t.coupling}, {"state", "piston"}, {"radius", b.radius}, {"bore", t.gap}, {"mass", b.mass},
                             {"stiffness", b.stiffness}, {"damping", b.damping},
                             {"naturalFrequencyHz", std::sqrt(b.stiffness / b.mass) / (2.0 * kPi)},
                             {"diameterCells", 2.0 * b.radius / o.cellSize}});
            continue;
        }
        const double a = num(p, "radius"), L = num(p, "length");
        bores.push_back({t.coupling, t.start, t.end, a, false, 0.0});
        json e = {{"coupling", t.coupling}, {"state", "open"}, {"radius", a}, {"length", L}, {"diameterCells", 2.0 * a / o.cellSize}};
        if (L > t.gap + 1e-9) {
            // A sleeve: the extra length protrudes into the cavity the neck leads to, along the axis, inside a rigid wall.
            const auto* to = lay.cavity(t.to);
            const Vec3 u = (t.start - t.end).normalized();  // from the 'to' axis back towards 'from'
            const Vec3 wallPoint = t.end + u * to->radius;
            const Vec3 inner = wallPoint - u * (L - t.gap);
            if ((L - t.gap) > to->radius * 1.5)
                return R::failure("'" + t.coupling + "' is " + std::to_string(L - t.gap) + " m longer than its gap: the sleeve would cross the cavity");
            const double wall = std::max(1.5 * o.cellSize, 1e-3);
            bores.push_back({t.coupling, wallPoint, inner, a, true, wall});
            e["state"] = "sleeved";
            e["sleeve"] = {{"into", t.to}, {"length", L - t.gap}, {"wall", wall},
                           {"note", "the neck's extra length protrudes into the cavity inside a rigid wall: its inner end is unflanged, which the lumped end correction does not distinguish"}};
        } else if (L < t.gap - 1e-9) {
            return R::failure("'" + t.coupling + "' is shorter in the configuration than its gap: the full-wave geometry cannot shorten it");
        }
        necks.push_back(e);
    }
    // The grid.
    const double dx = o.cellSize;
    const Vec3 lo = lay.lower - Vec3(o.margin, o.margin, o.margin);
    const Vec3 hi = lay.upper + Vec3(o.margin, o.margin, 0.0);
    fdtd::Problem pr;
    auto& g = pr.grid;
    g.dx = dx;
    g.nx = static_cast<int>(std::ceil((hi.x() - lo.x()) / dx));
    g.ny = static_cast<int>(std::ceil((hi.y() - lo.y()) / dx));
    const int nBody = static_cast<int>(std::ceil(-lo.z() / dx));
    g.nz = nBody + std::max(4, static_cast<int>(std::ceil(o.airAbove / dx)));
    const Vec3 origin(lo.x(), lo.y(), -nBody * dx);  // the corner of cell (0, 0, 0): z = 0 is a cell face
    auto model = buildComputingModel(d, o.configuration, [&] {
        ModelOptions m;
        m.viscous = o.viscousLumped;
        return m;
    }());
    if (!model)
        return R::failure(model.message());
    const double rho = model.value().medium.density, c0 = model.value().medium.soundSpeed;
    g.dt = 0.95 * fdtd::stabilityLimit(dx, c0, 3);
    g.materials = {fdtd::CellMaterial{"air", rho, c0, 0.0, false, false}, fdtd::CellMaterial{"rigid wall", 0.0, 0.0, 0.0, true, false}};
    g.boundary = {fdtd::BoundaryKind::Absorbing, fdtd::BoundaryKind::Absorbing, fdtd::BoundaryKind::Absorbing,
                  fdtd::BoundaryKind::Absorbing, fdtd::BoundaryKind::Rigid,     fdtd::BoundaryKind::Absorbing};
    g.cellMaterial.assign(g.interiorCells(), 0);
    auto centre = [&](int i, int j, int k) -> Vec3 { return origin + dx * Vec3(i + 0.5, j + 0.5, k + 0.5); };  // a Vec3, not an expression of a temporary
    size_t rigidCells = 0;
    std::map<std::string, size_t> cavityCells, boreCells;  // boreCells: a piston bore's air outside the cavities, by the cavity it opens into
    for (int k = 0; k < g.nz; ++k)
        for (int j = 0; j < g.ny; ++j)
            for (int i = 0; i < g.nx; ++i) {
                const Vec3 p = centre(i, j, k);
                bool air = p.z() > 0.0, inCavity = false;
                for (const auto& c : lay.cavities) {
                    const double r2 = (p.x() - c.x) * (p.x() - c.x) + (p.y() - c.y) * (p.y() - c.y);
                    if (r2 <= c.radius * c.radius && p.z() >= c.zBottom && p.z() <= c.zTop) {
                        air = true;
                        inCavity = true;
                        ++cavityCells[c.node];
                    }
                    if (c.open && r2 <= c.neckRadius * c.neckRadius && p.z() >= c.zTop && p.z() <= 0.0)
                        air = true;
                }
                bool wall = false;
                for (const auto& b : bores) {
                    const auto [r, t] = segmentDistance(p, b.a, b.b);
                    if (t < 0.0 || t > 1.0)
                        continue;
                    if (!b.sleeve && r <= b.radius) {
                        // The bore's air on each side of the piston's disk (the disk's own plane of cells is the piston).
                        if (b.piston && !inCavity && !air) {
                            const int axis = std::abs(b.b.x() - b.a.x()) > std::abs(b.b.y() - b.a.y()) ? 0 : 1;
                            const int index = axis == 0 ? i : j;
                            if (index != static_cast<int>(std::floor((b.piston->pistonAt[axis] - origin[axis]) / dx)))
                                ++boreCells[(p - b.piston->pistonAt).dot(b.b - b.a) < 0.0 ? b.piston->from : b.piston->to];
                        }
                        air = true;
                    }
                    if (b.sleeve && r > b.radius && r <= b.radius + b.wall)
                        wall = true;
                }
                if (!air || wall) {
                    g.cellMaterial[g.interiorIndex(i, j, k)] = 1;
                    ++rigidCells;
                }
            }
    // The pistons: a disk of rigid cells across each bore at its middle, one cell thick, on the solver's
    // mass-spring-damper boundary. Its cells' centres lie within the bore's radius of the axis.
    json pistonReport = json::array();
    for (const auto& b : bores) {
        if (!b.piston)
            continue;
        const Vec3 u = (b.b - b.a).normalized();
        fdtd::GridPiston q;
        q.axis = std::abs(u.x()) > 0.5 ? 0 : 1;
        q.mass = b.mass;
        q.stiffness = b.stiffness;
        q.damping = b.damping;
        q.label = b.coupling;
        const Vec3 at = b.piston->pistonAt;
        const int plane = static_cast<int>(std::floor((at[q.axis] - origin[q.axis]) / dx));
        const int reach = static_cast<int>(std::ceil(b.radius / dx)) + 1;
        const int ck = static_cast<int>(std::floor((at.z() - origin.z()) / dx));
        const int cAcross = static_cast<int>(std::floor((at[1 - q.axis] - origin[1 - q.axis]) / dx));
        for (int a2 = -reach; a2 <= reach; ++a2)
            for (int a1 = -reach; a1 <= reach; ++a1) {
                std::array<int, 3> cell{0, 0, ck + a2};
                cell[static_cast<size_t>(q.axis)] = plane;
                cell[static_cast<size_t>(1 - q.axis)] = cAcross + a1;
                if (cell[0] < 0 || cell[1] < 0 || cell[2] < 0 || cell[0] >= g.nx || cell[1] >= g.ny || cell[2] >= g.nz)
                    continue;
                const Vec3 c = centre(cell[0], cell[1], cell[2]), off = c - at;
                if ((off - off.dot(u) * u).norm() > b.radius + 1e-12)
                    continue;
                auto& m = g.cellMaterial[g.interiorIndex(cell[0], cell[1], cell[2])];
                if (m != 0)
                    continue;
                m = 1;
                ++rigidCells;
                q.cells.push_back(cell);
            }
        if (q.cells.empty())
            return R::failure("the piston '" + b.coupling + "' covers no cell: its radius is below the cell size");
        const double area = static_cast<double>(q.cells.size()) * dx * dx, design = kPi * b.radius * b.radius;
        pistonReport.push_back({{"coupling", b.coupling}, {"axis", q.axis == 0 ? "x" : "y"}, {"cells", q.cells.size()}, {"area", area},
                                {"design", design}, {"relative", area / design - 1.0}, {"centre", vec(at)}, {"mass", q.mass},
                                {"stiffness", q.stiffness}, {"damping", q.damping}, {"naturalFrequencyHz", q.naturalFrequencyHz()}});
        pr.pistons.push_back(std::move(q));
    }
    // The staircase: each neck's cross-section and each cavity's volume as the grid holds them, and
    // the lumped parameters of that geometry (an equivalent neck radius, a cavity length for the volume).
    json staircase = json::array();
    std::map<std::string, double> gridGeometry;
    const auto crossSection = [&](const Vec3& at, const Vec3& axis, double radius) {
        size_t cells = 0;
        const int reach = static_cast<int>(std::ceil(radius / dx)) + 2;
        const int ci = static_cast<int>(std::floor((at.x() - origin.x()) / dx)), cj = static_cast<int>(std::floor((at.y() - origin.y()) / dx)),
                  ck = static_cast<int>(std::floor((at.z() - origin.z()) / dx));
        for (int a1 = -reach; a1 <= reach; ++a1)
            for (int a2 = -reach; a2 <= reach; ++a2) {
                int i = ci, j = cj, k = ck;
                if (std::abs(axis.x()) > 0.5) {
                    j += a1;
                    k += a2;
                } else if (std::abs(axis.y()) > 0.5) {
                    i += a1;
                    k += a2;
                } else {
                    i += a1;
                    j += a2;
                }
                if (i < 0 || j < 0 || k < 0 || i >= g.nx || j >= g.ny || k >= g.nz)
                    continue;
                const Vec3 c = centre(i, j, k), off = c - at;
                if (g.cellMaterial[g.interiorIndex(i, j, k)] == 0 && (off - off.dot(axis) * axis).norm() <= radius + 1e-12)
                    ++cells;
            }
        return static_cast<double>(cells) * dx * dx;
    };
    for (const json& q : pistonReport) {
        const std::string id = q["coupling"].get<std::string>();
        staircase.push_back({{"kind", "piston"}, {"id", id}, {"area", q["area"]}, {"design", q["design"]}, {"relative", q["relative"]}});
        gridGeometry[id + ".radius"] = std::sqrt(q["area"].get<double>() / kPi);
    }
    for (const auto& b : bores) {
        if (b.sleeve || b.piston)
            continue;
        const double area = crossSection(0.5 * (b.a + b.b), (b.b - b.a).normalized(), b.radius), design = kPi * b.radius * b.radius;
        staircase.push_back({{"kind", "coupling neck"}, {"id", b.coupling}, {"area", area}, {"design", design}, {"relative", area / design - 1.0}});
        gridGeometry[b.coupling + ".radius"] = std::sqrt(area / kPi);
    }
    for (const auto& c : lay.cavities) {
        if (c.open) {
            const double area = crossSection(Vec3(c.x, c.y, 0.5 * c.zTop), Vec3::UnitZ(), c.neckRadius), design = kPi * c.neckRadius * c.neckRadius;
            staircase.push_back({{"kind", "mouth neck"}, {"id", c.node}, {"area", area}, {"design", design}, {"relative", area / design - 1.0}});
            gridGeometry[c.node + ".neckRadius"] = std::sqrt(area / kPi);
        }
        // A piston bore's air between the cavity's wall and the piston belongs to the cavity it opens into.
        const double v = kPi * c.radius * c.radius * (c.zTop - c.zBottom);
        const double bore = static_cast<double>(boreCells[c.node]) * dx * dx * dx;
        const double held = static_cast<double>(cavityCells[c.node]) * dx * dx * dx + bore;
        json e = {{"kind", "cavity"}, {"id", c.node}, {"volume", held}, {"design", v}, {"relative", held / v - 1.0}};
        if (bore > 0.0)
            e["pistonBore"] = bore;
        staircase.push_back(e);
        if (c.fromVolume)
            gridGeometry[c.node + ".volume"] = held;
        else
            gridGeometry[c.node + ".cavityLength"] = (c.zTop - c.zBottom) * held / v;
    }
    // The drive: a point source above the driven mouth.
    std::string driveChannel = o.drive;
    if (driveChannel.empty() && !model.value().inputs.empty())
        driveChannel = model.value().inputs.front();
    const computing::InputChannel* drive = nullptr;
    for (const auto& x : dev->network.inputs)
        if (x.id == driveChannel)
            drive = &x;
    if (!drive)
        return R::failure("the device has no input '" + driveChannel + "'");
    const auto* mouth = lay.cavity(drive->node);
    if (!mouth || !mouth->open)
        return R::failure("the input '" + driveChannel + "' is not at a mouth");
    if (!(o.sourceHeight > 0.5 * dx))
        return R::failure("the source must sit in the air above the baffle (at least half a cell)");
    auto cellOf = [&](const Vec3& p) {
        return std::array<int, 3>{static_cast<int>(std::floor((p.x() - origin.x()) / dx)), static_cast<int>(std::floor((p.y() - origin.y()) / dx)),
                                  static_cast<int>(std::floor((p.z() - origin.z()) / dx))};
    };
    const auto sc = cellOf(Vec3(mouth->x, mouth->y, o.sourceHeight));
    const Vec3 sourceAt = centre(sc[0], sc[1], sc[2]);
    fdtd::GridSource src;
    src.i = sc[0];
    src.j = sc[1];
    src.k = sc[2];
    src.strength = o.strength;
    if (o.waveform == "ricker") {
        src.waveform.kind = dsp::WaveformKind::Ricker;
        src.waveform.frequencyHz = o.frequencyHz;
    } else if (o.waveform == "burst") {
        src.waveform.kind = dsp::WaveformKind::ToneBurst;
        src.waveform.frequencyHz = o.frequencyHz;
        src.waveform.cycles = o.cycles;
    } else {
        return R::failure("the full-wave drive is a ricker pulse or a tone burst, not '" + o.waveform + "'");
    }
    if (Status st = src.waveform.validate(); !st)
        return R::failure(st.message());
    pr.sources.push_back(src);
    for (const auto& c : lay.cavities) {
        const auto pc = cellOf(Vec3(c.x, c.y, 0.5 * (c.zTop + c.zBottom)));
        fdtd::ProbeSpec p;
        p.label = c.node;
        p.i = pc[0];
        p.j = pc[1];
        p.k = pc[2];
        p.position = centre(pc[0], pc[1], pc[2]);
        pr.probes.push_back(p);
    }
    pr.steps = static_cast<long>(std::ceil(o.duration / g.dt));
    pr.recording.snapshotCount = o.frames;
    pr.recording.snapshotStride = o.frameStride;
    pr.recording.energySamples = 50;
    // The backend: an explicit choice; "fastest" is CUDA when it can hold the problem.
    g.compute.backend = compute::ComputeBackend::Cpu;
    if (o.backend == "cuda" || o.backend == "fastest") {
        compute::ComputeOptions cuda;
        cuda.backend = compute::ComputeBackend::Cuda;
        const Status ok = compute::checkBackend(cuda, g.stateBytes());
        if (ok)
            g.compute.backend = compute::ComputeBackend::Cuda;
        else if (o.backend == "cuda")
            return R::failure("CUDA cannot run this problem: " + ok.message());
    } else if (o.backend != "cpu") {
        return R::failure("the backend is cpu, cuda or fastest, not '" + o.backend + "'");
    }
    if (Status st = g.validate(); !st)
        return R::failure(st.message());
    fdtd::RunOutput out;
    const auto end = fdtd::run(pr, out, job);
    if (end.kind == fdtd::RunEnd::Kind::Cancelled)
        return R::failure("cancelled");
    if (end.kind != fdtd::RunEnd::Kind::Completed)
        return R::failure("the full-wave run did not complete: " + end.message);
    // The lumped network driven by the blocked pressure the same source makes on each mouth.
    const auto& m = model.value();
    computing::SampledSignals inputs;
    inputs.sampleRateHz = 1.0 / g.dt;
    const long n = pr.steps;
    json blocked = json::array();
    for (const auto& ch : m.inputs) {
        const computing::InputChannel* in = nullptr;
        for (const auto& x : dev->network.inputs)
            if (x.id == ch)
                in = &x;
        const auto* cm = lay.cavity(in->node);
        // <1/r> and <r> over the mouth's disk (polar quadrature); the delay r/c varies by less than (a/c) over it.
        double invR = 0.0, meanR = 0.0, weight = 0.0;
        const int nr = 16, na = 32;
        for (int ir = 0; ir < nr; ++ir)
            for (int ia = 0; ia < na; ++ia) {
                const double rr = cm->neckRadius * (ir + 0.5) / nr, th = 2.0 * kPi * (ia + 0.5) / na, w = rr;
                const Vec3 q(cm->x + rr * std::cos(th), cm->y + rr * std::sin(th), 0.0);
                const double r = (q - sourceAt).norm();
                invR += w / r;
                meanR += w * r;
                weight += w;
            }
        invR /= weight;
        meanR /= weight;
        computing::ChannelSignal s;
        s.channel = ch;
        s.quantity = "pressure";
        s.unit = "Pa";
        s.samples.resize(static_cast<size_t>(n + 1));
        for (long k = 0; k <= n; ++k) {
            const double t = static_cast<double>(k) * g.dt - meanR / c0;
            s.samples[static_cast<size_t>(k)] = 2.0 * rho * o.strength * src.waveform.value(t) * invR / (4.0 * kPi);
        }
        inputs.channels.push_back(std::move(s));
        blocked.push_back({{"channel", ch}, {"mouth", in->node}, {"meanDistance", meanR}, {"meanInverseDistance", invR},
                           {"meaning", "2 rho s(t - r/c) <1/r> / (4 pi): the source and its image in the rigid baffle, averaged over the mouth"}});
    }
    auto lumped = computingTransient(m, inputs, static_cast<double>(n) * g.dt, job);
    if (!lumped)
        return R::failure(lumped.message());
    // The same lumped network with the grid's own neck sections and cavity volumes: what is left is
    // the lumped physics, not the staircase.
    auto gridDesign = withParameters(d, o.configuration, gridGeometry);
    if (!gridDesign)
        return R::failure(gridDesign.message());
    ModelOptions mo;
    mo.viscous = o.viscousLumped;
    auto gridModel = buildComputingModel(gridDesign.value(), o.configuration, mo);
    if (!gridModel)
        return R::failure(gridModel.message());
    auto lumpedGrid = computingTransient(gridModel.value(), inputs, static_cast<double>(n) * g.dt, job);
    if (!lumpedGrid)
        return R::failure(lumpedGrid.message());
    // The cavities both models give, sample by sample: FDTD sample k is at (k + 1) dt, lumped sample k at k dt.
    json probes = json::array(), comparison = json::array();
    const size_t keep = static_cast<size_t>(std::max<long>(1, n / 2000));  // the traces kept in the result
    const size_t early = std::min<size_t>(static_cast<size_t>(n), static_cast<size_t>(std::lround(0.01 / g.dt)));
    const auto agreement = [&](const std::vector<double>& f, const computing::ChannelSignal& l, size_t upTo) {
        double diff = 0.0, ref = 0.0, sfl = 0.0, sff = 0.0, peakF = 0.0, peakL = 0.0;
        for (size_t k = 0; k < std::min(upTo, f.size()); ++k) {
            const double pf = f[k], pl = k + 1 < l.samples.size() ? l.samples[k + 1] : 0.0;
            diff += (pf - pl) * (pf - pl);
            ref += pl * pl;
            sfl += pf * pl;
            sff += pf * pf;
            peakF = std::max(peakF, std::abs(pf));
            peakL = std::max(peakL, std::abs(pl));
        }
        return json{{"relativeRms", ref > 0.0 ? std::sqrt(diff / ref) : 0.0},
                    {"correlation", sff > 0.0 && ref > 0.0 ? sfl / std::sqrt(sff * ref) : 0.0},
                    {"peakFdtd", peakF},
                    {"peakLumped", peakL},
                    {"peakRatio", peakL > 0.0 ? peakF / peakL : 0.0}};
    };
    for (const auto& tr : out.probes) {
        const computing::OutputChannel* outCh = nullptr;
        for (const auto& x : dev->network.outputs)
            if (x.node == tr.label && x.quantity == "pressure")
                outCh = &x;
        const computing::ChannelSignal* l = outCh ? lumped.value().outputs.find(outCh->id) : nullptr;
        const computing::ChannelSignal* lg = outCh ? lumpedGrid.value().outputs.find(outCh->id) : nullptr;
        json times = json::array(), fd = json::array(), lm = json::array(), lmg = json::array();
        for (size_t k = 0; k < tr.pressure.size(); k += keep) {
            times.push_back(static_cast<double>(k + 1) * g.dt);
            fd.push_back(tr.pressure[k]);
            if (l && lg) {
                lm.push_back(k + 1 < l->samples.size() ? l->samples[k + 1] : 0.0);
                lmg.push_back(k + 1 < lg->samples.size() ? lg->samples[k + 1] : 0.0);
            }
        }
        json pj = {{"node", tr.label}, {"position", vec(tr.position)}, {"times", times}, {"fdtd", fd}};
        if (l && lg) {
            pj["output"] = outCh->id;
            pj["lumped"] = lm;
            pj["lumpedGridGeometry"] = lmg;
            comparison.push_back({{"node", tr.label},
                                  {"output", outCh->id},
                                  {"nominal", agreement(tr.pressure, *l, tr.pressure.size())},
                                  {"nominalEarly", agreement(tr.pressure, *l, early)},
                                  {"gridGeometry", agreement(tr.pressure, *lg, tr.pressure.size())},
                                  {"gridGeometryEarly", agreement(tr.pressure, *lg, early)},
                                  {"earlySeconds", static_cast<double>(early) * g.dt},
                                  {"meaning", "relative RMS |p_fdtd - p_lumped| / |p_lumped| and correlation, over the run and over its first "
                                              "10 ms; against the lumped network of the design (nominal) and of the grid's own sections and "
                                              "volumes (gridGeometry). Over long runs a small frequency difference becomes a phase drift"}});
        }
        probes.push_back(pj);
    }
    // The modes, when the run is long enough to resolve them: the cavity spectra's peaks against the lumped network's undamped modes.
    json modes = json::object();
    const double T = static_cast<double>(n) * g.dt;
    if (o.waveform == "burst") {
        // A tone burst drives the network at its carrier: the strongest peak near a mode is the driven response,
        // not the mode (REQ-CHAT-20261130-008: a piston tuned away from the carrier would be matched to it).
        modes = {{"note", "a tone burst drives the network at its carrier: its spectrum is the driven response, so the modes are not identified "
                          "from it (a Ricker pulse excites them)"}};
    } else if (T >= 0.2) {
        auto lm = computingModes(m);
        auto lmg = computingModes(gridModel.value());
        std::vector<double> lumpedHz, lumpedGridHz;
        // A flow path through two mouths has no stiffness: its mode is at (numerically about) zero and is no resonance.
        if (lm)
            for (const auto& md : lm.value())
                if (md.undampedHz > 1.0)
                    lumpedHz.push_back(md.undampedHz);
        if (lmg)
            for (const auto& md : lmg.value())
                if (md.undampedHz > 1.0)
                    lumpedGridHz.push_back(md.undampedHz);
        std::map<double, int> votes;  // peak frequency -> cavities that show it
        json byCavity = json::array();
        for (const auto& tr : out.probes) {
            std::vector<double> f, mag;
            const double N = static_cast<double>(tr.pressure.size());
            const size_t step = std::max<size_t>(1, static_cast<size_t>(1.0 / (8.0 * 1500.0 * g.dt)));  // well above the band's Nyquist
            for (double ff = 50.0; ff <= 1500.0; ff += 0.25) {
                std::complex<double> a = 0.0;
                for (size_t k = 0; k < tr.pressure.size(); k += step) {
                    const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(k) / N);
                    a += w * tr.pressure[k] * std::polar(1.0, -2.0 * kPi * ff * static_cast<double>(k + 1) * g.dt);
                }
                f.push_back(ff);
                mag.push_back(std::abs(a));
            }
            const double top = *std::max_element(mag.begin(), mag.end());
            json peaks = json::array();
            for (size_t k = 1; k + 1 < mag.size(); ++k)
                if (mag[k] > mag[k - 1] && mag[k] >= mag[k + 1] && mag[k] > 0.05 * top) {
                    // A parabola through the three samples places the peak between them.
                    const double y0 = mag[k - 1], y1 = mag[k], y2 = mag[k + 1], den = y0 - 2.0 * y1 + y2;
                    const double fp = f[k] + (den != 0.0 ? 0.5 * (y0 - y2) / den : 0.0) * 0.25;
                    peaks.push_back({{"frequencyHz", fp}, {"relativeLevel", mag[k] / top}});
                }
            byCavity.push_back({{"node", tr.label}, {"peaks", peaks}});
        }
        json matched = json::array();
        for (size_t q = 0; q < lumpedHz.size(); ++q) {
            const double fl = lumpedHz[q];
            double best = 0.0, bestLevel = -1.0;
            for (const json& c : byCavity)
                for (const json& p : c["peaks"]) {
                    const double fp = p["frequencyHz"].get<double>();
                    if (std::abs(fp - fl) < 0.1 * fl && p["relativeLevel"].get<double>() > bestLevel) {
                        best = fp;
                        bestLevel = p["relativeLevel"].get<double>();
                    }
                }
            const double fg = q < lumpedGridHz.size() ? lumpedGridHz[q] : 0.0;
            matched.push_back({{"lumpedHz", fl}, {"lumpedGridGeometryHz", fg}, {"fdtdHz", bestLevel >= 0.0 ? json(best) : json()},
                               {"relativeDifference", bestLevel >= 0.0 ? json((best - fl) / fl) : json()},
                               {"relativeDifferenceGridGeometry", bestLevel >= 0.0 && fg > 0.0 ? json((best - fg) / fg) : json()}});
        }
        modes = {{"lumped", lumpedHz}, {"lumpedGridGeometry", lumpedGridHz}, {"cavities", byCavity}, {"matched", matched}, {"resolutionHz", 2.0 / T},
                 {"meaning", "the strongest peak within 10 % of each lumped undamped mode, among the cavities' Hann-windowed spectra"}};
    } else {
        modes = {{"note", "the run is shorter than 0.2 s: too short to resolve the modes"}};
    }
    // The frames on two planes: through the mouths' axes (x-z at y = the driven mouth's y) and through the coupling necks (x-y at z_c).
    json planes = json::array();
    if (!out.snapshots.empty()) {
        const int s = out.snapshotStride;
        const auto& sc3 = out.snapshotCells;
        const int jPlane = std::clamp(static_cast<int>(std::floor((mouth->y - origin.y()) / dx)) / s, 0, sc3[1] - 1);
        const int kPlane = std::clamp(static_cast<int>(std::floor((lay.zCouplings - origin.z()) / dx)) / s, 0, sc3[2] - 1);
        struct PlaneSpec {
            std::string id, meaning;
            int nu, nv;
            std::function<size_t(int, int)> index;
            Vec3 o, u, v;
        };
        const auto at = [&](int a, int b, int c) { return static_cast<size_t>(a) + static_cast<size_t>(sc3[0]) * (static_cast<size_t>(b) + static_cast<size_t>(sc3[1]) * static_cast<size_t>(c)); };
        const Vec3 c000 = centre(0, 0, 0);
        std::vector<PlaneSpec> specs = {
            {"mouths", "x-z through the driven mouth's axis: the source, the mouths, the cavities and the necks in that plane", sc3[0], sc3[2],
             [&](int a, int b) { return at(a, jPlane, b); }, c000 + Vec3(0, jPlane * s * dx, 0), Vec3((sc3[0] - 1) * s * dx, 0, 0),
             Vec3(0, 0, (sc3[2] - 1) * s * dx)},
            {"necks", "x-y at the coupling depth: every cavity and every coupling neck", sc3[0], sc3[1], [&](int a, int b) { return at(a, b, kPlane); },
             c000 + Vec3(0, 0, kPlane * s * dx), Vec3((sc3[0] - 1) * s * dx, 0, 0), Vec3(0, (sc3[1] - 1) * s * dx, 0)}};
        for (const auto& p : specs) {
            std::vector<std::uint8_t> bytes;
            bytes.reserve(static_cast<size_t>(p.nu) * p.nv * out.snapshots.size());
            json scale = json::array();
            for (const auto& snap : out.snapshots) {
                double top = 0.0;
                for (int b = 0; b < p.nv; ++b)
                    for (int a = 0; a < p.nu; ++a)
                        top = std::max(top, static_cast<double>(std::abs(snap[p.index(a, b)])));
                scale.push_back(top);
                for (int b = 0; b < p.nv; ++b)
                    for (int a = 0; a < p.nu; ++a) {
                        const double v = top > 0.0 ? snap[p.index(a, b)] / top : 0.0;
                        bytes.push_back(static_cast<std::uint8_t>(static_cast<std::int8_t>(std::lround(127.0 * v))));
                    }
            }
            planes.push_back({{"id", p.id}, {"meaning", p.meaning}, {"origin", vec(p.o)}, {"axisU", vec(p.u)}, {"axisV", vec(p.v)}, {"nu", p.nu},
                              {"nv", p.nv}, {"scale", scale}, {"data", toBase64(bytes)},
                              {"encoding", "per frame: nu * nv signed bytes (u fastest), value = byte / 127 * scale[frame] Pa"}});
        }
    }
    json frames = {{"times", out.snapshotTimes}, {"planes", planes}, {"stride", out.snapshotStride}};
    // The pistons: their motion over the run (as the probes, every keep-th sample) and their ledger.
    for (size_t q = 0; q < out.pistons.size() && q < pistonReport.size(); ++q) {
        const auto& tr = out.pistons[q];
        json times = json::array(), velocity = json::array(), displacement = json::array();
        for (size_t k = 0; k < tr.displacement.size(); k += keep) {
            times.push_back(static_cast<double>(k + 1) * g.dt);
            velocity.push_back(tr.velocity[k]);
            displacement.push_back(tr.displacement[k]);
        }
        const fdtd::PistonState& f = tr.final;
        json& e = pistonReport[q];
        e["times"] = times;
        e["velocity"] = velocity;
        e["displacement"] = displacement;
        e["traceMeaning"] = "the velocity at (k + 1/2) dt and the displacement at (k + 1) dt for sample time (k + 1) dt, along +axis (m/s, m)";
        e["ledger"] = {{"work", f.work}, {"kinetic", f.kinetic}, {"spring", f.spring}, {"dissipated", f.dissipated}, {"residual", f.residual()},
                       {"fieldWork", f.fieldWork},
                       {"meaning", "J: the pressure's work on the piston = its kinetic and spring energy + what its damper took (residual: what is "
                                   "left); fieldWork: what the field gave through the piston's faces"}};
    }
    computing::ComputationRecord rec;
    rec.computation = computing::ComputationClass::Simulated;
    rec.label = computing::DataLabel::Simulated;
    rec.producedBy = std::string(fdtd::kFdtdSolverId);
    rec.producedByVersion = std::string(kFullWaveVersion) + "/fdtd " + fdtd::kFdtdSolverVersion;
    rec.modelFidelity = "full-wave";
    rec.designKey = computing::contentKey(source);
    rec.configurationKey = computing::configurationKey(d, *cfg);
    rec.assumptions = {"linear acoustics in air at rest", "rigid walls, staircased at the cell size", "a rigid baffle at z = 0 (the network's face)",
                       "absorbing layers on the open faces of the grid"};
    rec.omittedEffects = {"viscous and thermal boundary-layer losses (the solver is inviscid)", "wall vibration", "nonlinear losses at the necks"};
    if (!pr.pistons.empty())
        rec.assumptions.push_back("pistons: rigid disks one cell thick on a mass-spring-damper boundary; a programmed stiffness is the material "
                                  "state's, computed before the run (sequential: the field does not act back on the material)");
    return json{{"format", "resonant.physical-computing-full-wave"},
                {"version", 1},
                {"label", "simulated"},
                {"computedIn", "this run"},
                {"created", utcNowIso8601()},
                {"design", d.identity.id},
                {"configuration", o.configuration},
                {"layout", lay.toJson()},
                {"necks", necks},
                {"grid", {{"cells", {g.nx, g.ny, g.nz}}, {"cellSize", dx}, {"dt", g.dt}, {"steps", n}, {"rigidCells", rigidCells},
                          {"origin", vec(origin)}, {"staircase", staircase}, {"backend", out.backend}, {"elapsedSeconds", out.elapsedSeconds},
                          {"cellUpdatesPerSecond", out.cellUpdatesPerSecond}}},
                {"drive", {{"channel", driveChannel}, {"mouth", drive->node}, {"source", vec(sourceAt)}, {"waveform", o.waveform},
                           {"frequencyHz", o.frequencyHz}, {"cycles", o.cycles}, {"strength", o.strength}, {"blocked", blocked}}},
                {"lumped", {{"viscous", o.viscousLumped}, {"record", computing::toJson(lumped.value().record)}, {"gridGeometry", gridGeometry}}},
                {"pistons", pistonReport},
                {"probes", probes},
                {"comparison", comparison},
                {"modes", modes},
                {"frames", frames},
                {"record", computing::toJson(rec)},
                {"statement", "the full-wave field of the network's own geometry, computed by the acoustic FDTD solver; simulated, not measured"},
                {"limitations", {"the solver is inviscid and the comparison uses the lumped model without viscous losses unless asked",
                                 "walls are staircased at the cell size (see the staircase report)",
                                 "the baffle is the grid's width, ended by absorbing layers"}}};
}

// --- the grid study and the frames --------------------------------------------------------------

Result<json> fullWaveGridStudy(const json& coarse, const json& fine)
{
    using R = Result<json>;
    if (coarse.value("configuration", std::string()) != fine.value("configuration", std::string()) || coarse.value("design", std::string()) != fine.value("design", std::string()))
        return R::failure("a grid study compares runs of one design and configuration");
    json rows = json::array();
    for (const json& c : coarse.value("comparison", json::array()))
        for (const json& f : fine.value("comparison", json::array()))
            if (c["node"] == f["node"])
                rows.push_back({{"node", c["node"]},
                                {"coarse", c["nominalEarly"]["relativeRms"]},
                                {"fine", f["nominalEarly"]["relativeRms"]},
                                {"peakRatioCoarse", c["nominal"]["peakRatio"]},
                                {"peakRatioFine", f["nominal"]["peakRatio"]},
                                {"change", std::abs(c["nominalEarly"]["relativeRms"].get<double>() - f["nominalEarly"]["relativeRms"].get<double>())}});
    json modes = json::array();
    const json cm = coarse["modes"].value("matched", json::array()), fm = fine["modes"].value("matched", json::array());
    for (size_t k = 0; k < std::min(cm.size(), fm.size()); ++k)
        if (cm[k]["fdtdHz"].is_number() && fm[k]["fdtdHz"].is_number())
            modes.push_back({{"lumpedHz", cm[k]["lumpedHz"]}, {"coarseHz", cm[k]["fdtdHz"]}, {"fineHz", fm[k]["fdtdHz"]},
                             {"gridChange", (fm[k]["fdtdHz"].get<double>() - cm[k]["fdtdHz"].get<double>()) / cm[k]["lumpedHz"].get<double>()}});
    return json{{"cellSizes", {coarse["grid"]["cellSize"], fine["grid"]["cellSize"]}}, {"comparison", rows}, {"modes", modes},
                {"meaning", "the change between two cell sizes: the grid's part of the full-wave result's uncertainty"}};
}

Result<std::vector<FullWavePlane>> fullWavePlanes(const json& run)
{
    using R = Result<std::vector<FullWavePlane>>;
    std::vector<FullWavePlane> out;
    if (!run.contains("frames"))
        return R::failure("the run has no frames");
    const size_t count = run["frames"].value("times", json::array()).size();
    for (const json& p : run["frames"].value("planes", json::array())) {
        FullWavePlane fp;
        fp.id = p.value("id", std::string());
        fp.origin = vecOf(p["origin"]);
        fp.axisU = vecOf(p["axisU"]);
        fp.axisV = vecOf(p["axisV"]);
        fp.nu = p.value("nu", 0);
        fp.nv = p.value("nv", 0);
        auto bytes = fromBase64(p.value("data", std::string()));
        if (!bytes)
            return R::failure(bytes.message());
        const size_t per = static_cast<size_t>(fp.nu) * static_cast<size_t>(fp.nv);
        if (per == 0 || bytes.value().size() != per * count || p["scale"].size() != count)
            return R::failure("the plane '" + fp.id + "' does not hold " + std::to_string(count) + " frames of " + std::to_string(per) + " samples");
        for (size_t f = 0; f < count; ++f) {
            std::vector<float> frame(per);
            const double scale = p["scale"][f].get<double>();
            for (size_t i = 0; i < per; ++i)
                frame[i] = static_cast<float>(static_cast<std::int8_t>(bytes.value()[f * per + i]) / 127.0 * scale);
            fp.frames.push_back(std::move(frame));
        }
        out.push_back(std::move(fp));
    }
    return out;
}

}  // namespace resonant::coupling
