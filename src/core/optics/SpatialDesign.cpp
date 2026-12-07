#include "optics/SpatialDesign.h"

#include "optics/ImageFile.h"
#include "optics/SurfaceDesign.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numeric>

namespace resonant::optics {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Result<Vec3> readVec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3 || !a[0].is_number() || !a[1].is_number() || !a[2].is_number())
        return Result<Vec3>::failure(std::string("'") + key + "' must be [x, y, z]");
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

Vec3 elementCentre(const DesignSpec& s)
{
    auto c = readVec(s.element, "center", Vec3::Zero());
    return c ? c.value() : Vec3::Zero();
}

// Two unit vectors perpendicular to `axis` (and to each other), the first as close to `hint` as can be.
void basis(const Vec3& axis, const Vec3& hint, Vec3& e1, Vec3& e2)
{
    const Vec3 a = axis.normalized();
    Vec3 h = hint - a * a.dot(hint);
    if (h.norm() < 1e-9)
        h = std::abs(a.x()) < 0.9 ? Vec3::UnitX() - a * a.x() : Vec3::UnitY() - a * a.y();
    e1 = h.normalized();
    e2 = a.cross(e1).normalized();
}

long voxelAt(const FluenceGrid& g, const Vec3& p)
{
    const int i = int(std::floor((p.x() - g.lower.x()) / g.cell.x()));
    const int j = int(std::floor((p.y() - g.lower.y()) / g.cell.y()));
    const int k = int(std::floor((p.z() - g.lower.z()) / g.cell.z()));
    if (i < 0 || j < 0 || k < 0 || i >= g.nx || j >= g.ny || k >= g.nz)
        return -1;
    return long(g.index(i, j, k));
}

// The densest voxel within `radius` of `p` across its own slice of constant z (-1: none lit).
long slicePeak(const FluenceGrid& g, const Vec3& p, double radius)
{
    const int k = int(std::floor((p.z() - g.lower.z()) / g.cell.z()));
    if (k < 0 || k >= g.nz)
        return -1;
    long best = -1;
    double value = 0;
    for (int j = 0; j < g.ny; ++j)
        for (int i = 0; i < g.nx; ++i) {
            const Vec3 c = g.cellCentre(i, j, k);
            if (std::hypot(c.x() - p.x(), c.y() - p.y()) > radius)
                continue;
            const std::size_t q = g.index(i, j, k);
            if (g.energy[q] > value) {
                value = g.energy[q];
                best = long(q);
            }
        }
    return best;
}

double meanEnergyDensity(const FluenceGrid& g)
{
    double s = 0;
    for (std::size_t c = 0; c < g.cells(); ++c)
        s += g.energyDensity(c);
    return g.cells() ? s / double(g.cells()) : 0.0;
}

Vec3 voxelCentre(const FluenceGrid& g, long c)
{
    const std::size_t u = std::size_t(c);
    return g.cellCentre(int(u % std::size_t(g.nx)), int((u / std::size_t(g.nx)) % std::size_t(g.ny)), int(u / (std::size_t(g.nx) * g.ny)));
}

int fidelityCells(Fidelity f)
{
    switch (f) {
    case Fidelity::Preview:
        return 64;
    case Fidelity::Standard:
        return 96;
    default:
        return 144;
    }
}

}  // namespace

Vec3 SpatialPart::centre() const
{
    if (kind == "line")
        return 0.5 * (from + to);
    if (kind == "plane")
        return plane.surface.center();
    return position;
}

json SpatialTile::toJson() const
{
    return {{"center", json::array({cu, cv})}, {"size", json::array({width, height})}};
}

json SpatialSpec::toJson() const
{
    json j = raw;
    j["format"] = "resonant.spatial-design";
    j["version"] = 1;
    return j;
}

Result<SpatialSpec> SpatialSpec::fromJson(const json& j, const std::string& baseDirectory)
{
    using R = Result<SpatialSpec>;
    if (!j.is_object())
        return R::failure("a spatial design is a JSON object");
    if (j.contains("format") && j.value("format", std::string()) != "resonant.spatial-design")
        return R::failure("not a resonant.spatial-design document");
    if (j.value("version", 1) != 1)
        return R::failure("unsupported spatial design version (this build reads version 1)");
    json common = j;
    for (const char* k : {"format", "parts", "probeRadius", "volume", "targets", "selected"})
        common.erase(k);
    // The common part is read as a caustic design whose target is a placeholder: a plane half a metre
    // in front of the element with a uniform rectangle. Only its source, element and settings are used.
    {
        const json e = j.value("element", json::object());
        auto c0 = readVec(e, "center", Vec3::Zero());
        auto n0 = readVec(e, "normal", Vec3::UnitZ());
        auto u0 = readVec(e, "up", Vec3::UnitY());
        if (!c0 || !n0 || !u0 || n0.value().norm() <= 0)
            return R::failure("the design's element needs a centre, a normal and an up vector");
        const Vec3 nn = n0.value().normalized();
        common["target"] = {{"id", "spatial-reference"},
                            {"surface", {{"shape", "plane"}, {"center", arr(c0.value() + 0.5 * nn)}, {"normal", arr(-nn)},
                                         {"up", arr(u0.value())}, {"width", 0.2}, {"height", 0.2}}},
                            {"absorbs", true}};
        common["distribution"] = {{"kind", "shapes"}, {"shapes", json::array({{{"type", "rectangle"}, {"center", json::array({0.0, 0.0})},
                                                                                {"size", json::array({0.1, 0.1})}}})}};
    }
    auto base = DesignSpec::fromJson(common, baseDirectory);
    if (!base)
        return R::failure(base.message());
    SpatialSpec s;
    s.base = base.take();
    s.raw = j;
    s.probeRadius = j.value("probeRadius", s.probeRadius);
    if (!(s.probeRadius > 0))
        return R::failure("the probes' radius is positive");
    if (j.contains("volume")) {
        auto v = OpticalVolume::fromJson(j.at("volume"));
        if (!v)
            return R::failure(v.message());
        s.volume = v.take();
    }
    const Vec3 centre = elementCentre(s.base);
    auto nrm = readVec(s.base.element, "normal", Vec3::UnitZ());
    auto upv = readVec(s.base.element, "up", Vec3::UnitY());
    const Vec3 normal = (nrm ? nrm.value() : Vec3::UnitZ()).normalized();
    const json parts = j.value("parts", json::array());
    if (!parts.is_array() || parts.empty())
        return R::failure("a spatial design needs a list of parts");
    int n = 0;
    for (const json& p : parts) {
        ++n;
        const std::string kind = p.value("kind", std::string());
        SpatialPart part;
        part.kind = kind;
        part.id = p.value("id", kind + "-" + std::to_string(n));
        part.weight = p.value("weight", 1.0);
        if (!(part.weight > 0))
            return R::failure("part '" + part.id + "': its weight is positive");
        if (kind == "point") {
            auto pos = readVec(p, "position", Vec3::Zero());
            if (!pos || !p.contains("position"))
                return R::failure("point '" + part.id + "' needs \"position\": [x, y, z]");
            part.position = pos.value();
            s.parts.push_back(part);
        } else if (kind == "line") {
            auto a = readVec(p, "from", Vec3::Zero()), b = readVec(p, "to", Vec3::Zero());
            if (!a || !b || !p.contains("from") || !p.contains("to") || (b.value() - a.value()).norm() <= 0)
                return R::failure("line '" + part.id + "' needs distinct \"from\" and \"to\" points");
            part.from = a.value();
            part.to = b.value();
            s.parts.push_back(part);
        } else if (kind == "curve") {
            const std::string curve = p.value("curve", std::string("arc"));
            const int count = p.value("count", 6);
            auto c = readVec(p, "center", centre + 0.4 * normal);
            auto ax = readVec(p, "axis", normal);
            const double radius = p.value("radius", 0.02);
            if (!c || !ax || count < 2 || count > 64 || !(radius > 0) || ax.value().norm() <= 0)
                return R::failure("curve '" + part.id + "' needs a center, an axis, a positive radius and 2 to 64 points");
            Vec3 e1, e2;
            basis(ax.value(), upv ? upv.value() : Vec3::UnitY(), e1, e2);
            const Vec3 axis = ax.value().normalized();
            for (int k = 0; k < count; ++k) {
                double a0 = 0, z = 0;
                if (curve == "arc") {
                    const double from = p.value("from", 0.0), to = p.value("to", 180.0);
                    a0 = (from + (to - from) * k / double(count - 1)) * kPi / 180.0;
                } else if (curve == "helix") {
                    const double turns = p.value("turns", 1.0), pitch = p.value("pitch", 0.05);
                    a0 = 2 * kPi * turns * k / double(count - 1);
                    z = pitch * turns * (k / double(count - 1) - 0.5);
                } else {
                    return R::failure("curve '" + part.id + "': \"arc\" or \"helix\"");
                }
                SpatialPart q;
                q.kind = "point";
                q.id = part.id + "-" + std::to_string(k + 1);
                q.curve = part.id;
                q.weight = part.weight / count;
                q.position = c.value() + radius * (std::cos(a0) * e1 + std::sin(a0) * e2) + z * axis;
                s.parts.push_back(q);
            }
        } else if (kind == "plane") {
            auto t = OpticalTarget::fromJson(p.value("target", json::object()));
            if (!t)
                return R::failure("plane '" + part.id + "': " + t.message());
            part.plane = t.take();
            if (part.plane.surface.shape() != SurfaceShape::Plane)
                return R::failure("plane '" + part.id + "': its target is a plane");
            part.plane.id = part.id;
            part.plane.absorbs = false;  // a detector: light passes to the parts beyond
            part.distribution = p.value("distribution", json::object());
            if (part.distribution.empty())
                return R::failure("plane '" + part.id + "' needs a distribution");
            s.parts.push_back(part);
        } else {
            return R::failure("part '" + part.id + "': unknown kind '" + kind + "' (point, line, curve, plane)");
        }
    }
    // Every part must be where the light goes: in front of the designed face.
    for (const SpatialPart& p : s.parts) {
        const std::vector<Vec3> pts = p.kind == "line" ? std::vector<Vec3>{p.from, p.to} : std::vector<Vec3>{p.centre()};
        for (const Vec3& q : pts)
            if ((q - centre).dot(normal) <= 0)
                return R::failure("part '" + p.id + "' lies behind the element (the light leaves along its normal)");
    }
    return s;
}

namespace {

struct Layout {
    std::vector<SpatialTile> tiles;  // per part, in the spec's order
};

// Rows of tiles over a W x H aperture, areas in proportion to the weights; the parts ordered by where
// they lie across the element (pu along its x axis, pv along its up axis).
Layout layoutRows(const std::vector<double>& weights, const std::vector<double>& pu, const std::vector<double>& pv, double W, double H, int rows)
{
    const std::size_t K = weights.size();
    Layout out;
    out.tiles.resize(K);
    std::vector<std::size_t> order(K);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return pv[a] > pv[b]; });  // top row first
    const double total = std::accumulate(weights.begin(), weights.end(), 0.0);
    double top = 0.5 * H;
    std::size_t next = 0;
    for (int r = 0; r < rows && next < K; ++r) {
        const std::size_t inRow = (K - next) / std::size_t(rows - r) + (((K - next) % std::size_t(rows - r)) ? 1 : 0);
        std::vector<std::size_t> row(order.begin() + long(next), order.begin() + long(next + inRow));
        next += inRow;
        std::stable_sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return pu[a] < pu[b]; });
        double rowWeight = 0;
        for (std::size_t k : row)
            rowWeight += weights[k];
        const double h = next == K ? top + 0.5 * H : H * rowWeight / total;
        double left = -0.5 * W;
        for (std::size_t q = 0; q < row.size(); ++q) {
            const std::size_t k = row[q];
            const double w = q + 1 == row.size() ? 0.5 * W - left : W * weights[k] / rowWeight;
            out.tiles[k] = {left + 0.5 * w, top - 0.5 * h, w, h};
            left += w;
        }
        top -= h;
    }
    return out;
}

// The number of rows whose tiles are closest to square (the worst tile's aspect ratio is smallest):
// a long, narrow tile wastes its light at its seams.
Layout layoutTiles(const std::vector<double>& weights, const std::vector<double>& pu, const std::vector<double>& pv, double W, double H)
{
    Layout best;
    double bestAspect = std::numeric_limits<double>::infinity();
    for (int rows = 1; rows <= int(weights.size()); ++rows) {
        Layout l = layoutRows(weights, pu, pv, W, H, rows);
        double worst = 0;
        for (const SpatialTile& t : l.tiles)
            worst = std::max(worst, std::max(t.width / t.height, t.height / t.width));
        if (worst < bestAspect - 1e-9) {
            bestAspect = worst;
            best = std::move(l);
        }
    }
    return best;
}

int tileOf(const std::vector<SpatialTile>& tiles, double x, double y)
{
    int best = 0;
    double bestDistance = std::numeric_limits<double>::infinity();
    for (std::size_t k = 0; k < tiles.size(); ++k) {
        const SpatialTile& t = tiles[k];
        const double dx = std::max(0.0, std::abs(x - t.cu) - 0.5 * t.width), dy = std::max(0.0, std::abs(y - t.cv) - 0.5 * t.height);
        const double d = std::hypot(dx, dy);
        // Inside (d = 0): the first tile that holds the point; on a shared edge, the one whose centre is nearer.
        const double key = d > 0 ? d : -1.0 / (1.0 + std::hypot(x - t.cu, y - t.cv));
        if (key < bestDistance) {
            bestDistance = key;
            best = int(k);
        }
    }
    return best;
}

}  // namespace

Result<SpatialResult> runSpatialDesign(const SpatialSpec& spec, const TraceControl& control)
{
    using R = Result<SpatialResult>;
    SpatialResult out;
    out.spec = spec;
    auto whole = prepareDesign(spec.base);
    if (!whole)
        return R::failure(whole.message());
    const DesignProblem& P = whole.value();
    const OpticalSurface& base = P.base;
    const Mat3 axes = base.axes();
    const Vec3 ex = axes.col(0), ey = axes.col(1);
    const double W = base.width(), H = base.height();
    const Vec3 centre = elementCentre(spec.base);
    const std::size_t K = spec.parts.size();

    // The tiles.
    std::vector<double> weights(K), pu(K), pv(K);
    for (std::size_t k = 0; k < K; ++k) {
        weights[k] = spec.parts[k].weight;
        const Vec3 d = spec.parts[k].centre() - centre;
        pu[k] = d.dot(ex);
        pv[k] = d.dot(ey);
    }
    const Layout layout = layoutTiles(weights, pu, pv, W, H);
    const double totalWeight = std::accumulate(weights.begin(), weights.end(), 0.0);
    const int tileShare = int(K) + 1;  // progress: each tile, then the evaluation
    for (std::size_t k = 0; k < K; ++k) {
        if (control.cancelled && control.cancelled())
            return R::failure("cancelled");
        const SpatialPart& part = spec.parts[k];
        const SpatialTile& tile = layout.tiles[k];
        SpatialPartResult pr;
        pr.part = part;
        pr.tile = tile;
        pr.share = weights[k] / totalWeight;
        DesignSpec ts = spec.base;
        ts.id = spec.base.id + "-" + part.id;
        ts.element["center"] = arr(centre + tile.cu * ex + tile.cv * ey);
        ts.element["width"] = tile.width;
        ts.element["height"] = tile.height;
        if (part.kind == "plane") {
            ts.target = part.plane;
            ts.target.absorbs = true;
            ts.distribution = part.distribution;
            ts.targets = json();
            TraceControl tc;
            tc.cancelled = control.cancelled;
            if (control.progress)
                tc.progress = [&, k](double f) { control.progress((double(k) + f) / tileShare); };
            auto d = runDesign(ts, tc);
            if (!d)
                return R::failure("plane '" + part.id + "': " + d.message());
            pr.field = d.value().surface.field;
            pr.target = d.value().target;
            pr.design = {{"kind", "caustic design of the tile"},
                         {"surface", d.value().surface.summary()},
                         {"aloneMetrics", d.value().finalMetrics.toJson()},
                         {"aloneEfficiency", d.value().finalEfficiency}};
        } else {
            auto tp = prepareDesign(ts);
            if (!tp)
                return R::failure("part '" + part.id + "': " + tp.message());
            const DesignProblem& T = tp.value();
            const int mx = T.surface.nodesX, my = T.surface.nodesY;
            const double tw = T.base.width(), th = T.base.height();
            std::vector<Vec3> aims(std::size_t(mx) * my);
            const bool alongX = tw >= th;
            const Vec3 longAxis = alongX ? T.base.axes().col(0) : T.base.axes().col(1);
            const bool flip = part.kind == "line" && (part.to - part.from).dot(longAxis) < 0;
            for (int j = 0; j < my; ++j)
                for (int i = 0; i < mx; ++i) {
                    Vec3 aim = part.position;
                    if (part.kind == "line") {
                        double s = alongX ? double(i) / (mx - 1) : double(j) / (my - 1);
                        if (flip)
                            s = 1 - s;
                        aim = part.from + s * (part.to - part.from);
                    }
                    aims[std::size_t(j) * mx + i] = aim;
                }
            auto surface = constructSurfaceToPoints(aims, T.geometry, T.surface);
            if (!surface)
                return R::failure("part '" + part.id + "': " + surface.message());
            pr.field = surface.value().field;
            pr.design = {{"kind", part.kind == "line" ? "focal-line zone" : "lens zone"}, {"surface", surface.value().summary()}};
            if (control.progress)
                control.progress((double(k) + 1) / tileShare);
        }
        out.parts.push_back(std::move(pr));
    }

    // Join the tiles on the whole element's node grid, matched across the seams.
    // The joined relief on a grid twice as fine as one design's: the tiles keep their own detail, and
    // the ramps where one tile's relief meets the next (one node spacing wide) waste less light.
    const int mx = std::min(2 * P.surface.nodesX - 1, 1025), my = std::min(2 * P.surface.nodesY - 1, 1025);
    const double hx = W / (mx - 1), hy = H / (my - 1);
    auto nodeX = [&](int i) { return -0.5 * W + i * hx; };
    auto nodeY = [&](int j) { return -0.5 * H + j * hy; };
    std::vector<int> owner(std::size_t(mx) * my);
    for (int j = 0; j < my; ++j)
        for (int i = 0; i < mx; ++i)
            owner[std::size_t(j) * mx + i] = tileOf(layout.tiles, nodeX(i), nodeY(j));
    auto tileHeight = [&](std::size_t k, double x, double y) {
        const SpatialTile& t = layout.tiles[k];
        return out.parts[k].field.at(x - t.cu, y - t.cv);
    };
    struct Seam {
        int a, b;
        double d;
    };
    std::vector<Seam> seams;
    for (int j = 0; j < my; ++j)
        for (int i = 0; i < mx; ++i) {
            const int a = owner[std::size_t(j) * mx + i];
            for (int dir = 0; dir < 2; ++dir) {
                const int i2 = i + (dir == 0), j2 = j + (dir == 1);
                if (i2 >= mx || j2 >= my)
                    continue;
                const int b = owner[std::size_t(j2) * mx + i2];
                if (a == b)
                    continue;
                const double x = 0.5 * (nodeX(i) + nodeX(i2)), y = 0.5 * (nodeY(j) + nodeY(j2));
                seams.push_back({a, b, tileHeight(std::size_t(a), x, y) - tileHeight(std::size_t(b), x, y)});
            }
        }
    Eigen::VectorXd offset = Eigen::VectorXd::Zero(long(K));
    if (K > 1 && !seams.empty()) {
        Eigen::MatrixXd A = Eigen::MatrixXd::Zero(long(K), long(K));
        Eigen::VectorXd b = Eigen::VectorXd::Zero(long(K));
        for (const Seam& s : seams) {
            A(s.a, s.a) += 1;
            A(s.b, s.b) += 1;
            A(s.a, s.b) -= 1;
            A(s.b, s.a) -= 1;
            b(s.a) -= s.d;
            b(s.b) += s.d;
        }
        A(0, 0) += 1.0;  // the first tile's offset is the reference
        offset = A.ldlt().solve(b);
    }
    double s2 = 0;
    for (const Seam& s : seams) {
        const double r = s.d + offset(s.a) - offset(s.b);
        s2 += r * r;
        out.seamMax = std::max(out.seamMax, std::abs(r));
    }
    out.seamRms = seams.empty() ? 0.0 : std::sqrt(s2 / double(seams.size()));
    out.field = HeightField::flat(mx, my, W, H);
    for (int j = 0; j < my; ++j)
        for (int i = 0; i < mx; ++i) {
            const std::size_t k = std::size_t(owner[std::size_t(j) * mx + i]);
            out.field.z[std::size_t(j) * mx + i] = tileHeight(k, nodeX(i), nodeY(j)) + offset(long(k));
        }
    const double lowest = out.field.minZ();
    for (double& z : out.field.z)
        z -= lowest;  // the relief stands on the base plane

    // The evaluation in three dimensions.
    OpticalScene sc = P.spec.scene(&out.field);  // the source fitted to the whole element
    sc.targets.clear();
    for (const SpatialPart& p : spec.parts)
        if (p.kind == "plane")
            sc.targets.push_back(p.plane);
    // A point's depth is measured along its beam: probes a quarter of the throw before and after it
    // (a slowly converging beam fills one voxel over a long stretch, so the voxels resolve the focus
    // across the beam much better than along it).
    auto beamAxis = [&](std::size_t k, double& throwLength) {
        const SpatialTile& t = layout.tiles[k];
        const Vec3 from = centre + t.cu * ex + t.cv * ey;
        const Vec3 d = spec.parts[k].position - from;
        throwLength = d.norm();
        return Vec3(d / throwLength);
    };
    for (std::size_t k = 0; k < K; ++k) {
        const SpatialPart& p = spec.parts[k];
        if (p.kind == "point") {
            double L = 0;
            const Vec3 u = beamAxis(k, L);
            sc.probes.push_back({p.id, p.position, spec.probeRadius});
            sc.probes.push_back({p.id + "@before", p.position - 0.25 * L * u, spec.probeRadius});
            sc.probes.push_back({p.id + "@after", p.position + 0.25 * L * u, spec.probeRadius});
        } else if (p.kind == "line") {
            for (int q = 0; q < 7; ++q)
                sc.probes.push_back({p.id + "@" + std::to_string(q + 1), p.from + ((q + 0.5) / 7.0) * (p.to - p.from), spec.probeRadius});
        }
    }
    if (spec.volume) {
        out.volume = *spec.volume;
    } else {
        Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
        auto grow = [&](const Vec3& q) {
            lo = lo.cwiseMin(q);
            hi = hi.cwiseMax(q);
        };
        for (const SpatialPart& p : spec.parts) {
            if (p.kind == "line") {
                grow(p.from);
                grow(p.to);
            } else if (p.kind == "plane") {
                const Mat3 a = p.plane.surface.axes();
                for (int sx : {-1, 1})
                    for (int sy : {-1, 1})
                        grow(p.plane.surface.center() + 0.5 * sx * p.plane.surface.width() * a.col(0) + 0.5 * sy * p.plane.surface.height() * a.col(1));
            } else {
                grow(p.position);
            }
        }
        Vec3 size = (hi - lo).cwiseMax(Vec3::Constant(0.01));
        size *= 1.4;
        out.volume.id = "volume";
        out.volume.name = "the parts' surroundings";
        out.volume.center = 0.5 * (lo + hi);
        out.volume.size = size;
        const int n = fidelityCells(spec.base.settings.fidelity);
        const double longest = size.maxCoeff();
        out.volume.nx = std::max(8, int(std::lround(n * size.x() / longest)));
        out.volume.ny = std::max(8, int(std::lround(n * size.y() / longest)));
        out.volume.nz = std::max(8, int(std::lround(n * size.z() / longest)));
    }
    sc.volumes = {out.volume};
    sc.settings = P.trace;
    out.scene = sc;
    auto compiled = compile(sc);
    if (!compiled)
        return R::failure("the evaluation scene: " + compiled.message());
    TraceControl tc;
    tc.cancelled = control.cancelled;
    if (control.progress)
        tc.progress = [&](double f) { control.progress((double(K) + f) / tileShare); };
    out.trace = trace(compiled.value(), tc);
    if (out.trace.cancelled)
        return R::failure("cancelled");

    // What each part received.
    const FluenceGrid& g = out.trace.volumes.front();
    const double meanU = meanEnergyDensity(g);
    const double emitted = out.trace.ledger.incident;
    const double cellMax = std::max({g.cell.x(), g.cell.y(), g.cell.z()});
    json partsJson = json::array();
    for (std::size_t k = 0; k < out.parts.size(); ++k) {
        SpatialPartResult& pr = out.parts[k];
        const SpatialPart& p = pr.part;
        json m = {{"id", p.id}, {"kind", p.kind}, {"share", pr.share}, {"tile", pr.tile.toJson()}};
        if (p.kind == "point") {
            auto probePower = [&](const std::string& id) {
                const ProbeResult* probe = out.trace.probe(id);
                return probe ? probe->power : 0.0;
            };
            const double power = probePower(p.id);
            double L = 0;
            beamAxis(k, L);
            m["target"] = arr(p.position);
            m["probePower"] = power;
            m["probeFraction"] = emitted > 0 ? power / emitted : 0.0;
            m["ofItsShare"] = emitted > 0 && pr.share > 0 ? power / (emitted * pr.share) : 0.0;
            m["depth"] = {{"offset", 0.25 * L},
                          {"before", probePower(p.id + "@before")},
                          {"at", power},
                          {"after", probePower(p.id + "@after")},
                          {"meaning", "the power through the probe at the point and a quarter of the throw before and after it "
                                      "along the beam: the light is concentrated at the point's depth"}};
            // Across the beam: the densest voxel in the point's own depth slice, near the point.
            const long peak = slicePeak(g, p.position, std::max(3 * spec.probeRadius, 3 * cellMax));
            if (peak >= 0) {
                const Vec3 at = voxelCentre(g, peak);
                m["peak"] = {{"position", arr(at)},
                             {"distance", (at - p.position).norm()},
                             {"lateralDistance", std::hypot(at.x() - p.position.x(), at.y() - p.position.y())},
                             {"energyDensity", g.energyDensity(std::size_t(peak))},
                             {"concentration", meanU > 0 ? g.energyDensity(std::size_t(peak)) / meanU : 0.0}};
            }
            if (!p.curve.empty())
                m["curve"] = p.curve;
        } else if (p.kind == "line") {
            json probes = json::array(), profile = json::array();
            double lo = std::numeric_limits<double>::infinity(), hi = 0, sum = 0, along = 0;
            for (int q = 0; q < 7; ++q) {
                const ProbeResult* probe = out.trace.probe(p.id + "@" + std::to_string(q + 1));
                const double w = probe ? probe->power : 0.0;
                probes.push_back(w);
                lo = std::min(lo, w);
                hi = std::max(hi, w);
                sum += w;
            }
            for (int q = 0; q <= 32; ++q) {
                const long c = voxelAt(g, p.from + (q / 32.0) * (p.to - p.from));
                const double u = c >= 0 ? g.energyDensity(std::size_t(c)) : 0.0;
                profile.push_back(u);
                along += u;
            }
            along /= 33.0;
            m["from"] = arr(p.from);
            m["to"] = arr(p.to);
            m["probePowers"] = probes;
            m["probeUniformity"] = hi > 0 ? lo / hi : 0.0;
            m["probeMean"] = sum / 7.0;
            m["energyDensityAlong"] = profile;
            m["concentration"] = meanU > 0 ? along / meanU : 0.0;
        } else {
            const IrradianceMap* map = out.trace.map(p.id);
            if (map) {
                pr.result = Raster(map->nx, map->ny);
                pr.result.v = map->power;
                const TargetDistribution t =
                    (pr.target.nx == map->nx && pr.target.ny == map->ny) ? pr.target : pr.target.resampled(map->nx, map->ny);
                pr.target = t;
                const ImageComparison c = compareImages(pr.result, t.raster(), t.mask);
                double inMask = 0;
                for (std::size_t q = 0; q < map->cells(); ++q)
                    if (q < t.mask.size() && t.mask[q])
                        inMask += map->power[q];
                m["metrics"] = c.toJson();
                m["onPlane"] = map->total();
                m["inLitRegion"] = inMask;
                m["note"] = "the detector records all light crossing it, its own tile's and any other tile's on the way past";
            }
        }
        pr.metrics = m;
        partsJson.push_back(m);
    }
    out.report = {{"format", "resonant.spatial-design-report"},
                  {"id", spec.base.id},
                  {"name", spec.base.name},
                  {"statement", geometricOpticsStatement()},
                  {"meaning", "concentrations of rays at places in space, measured as power through probes and energy density "
                              "near them; not a three-dimensional image (RES-COPT-003)"},
                  {"element", {{"nodes", json::array({mx, my})}, {"sag", out.field.maxZ() - out.field.minZ()}, {"seamRms", out.seamRms},
                               {"seamMax", out.seamMax}}},
                  {"parts", partsJson},
                  {"volume", g.summary()},
                  {"trace", out.trace.summary(compiled.value())}};
    json designs = json::array();
    for (const SpatialPartResult& pr : out.parts)
        designs.push_back({{"id", pr.part.id}, {"design", pr.design}});
    out.report["tiles"] = designs;
    if (control.progress)
        control.progress(1.0);
    return out;
}

Status writeSpatialOutputs(const SpatialResult& r, const std::string& folder)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec)
        return Status::failure("cannot create " + folder + ": " + ec.message());
    const fs::path dir(folder);
    {
        Raster relief(r.field.nx, r.field.ny);
        relief.v = r.field.z;
        if (Status s = writeGrayPng((dir / "relief.png").string(), relief, std::max(r.field.maxZ(), 1e-12)); !s)
            return s;
    }
    if (r.trace.volumes.empty())
        return Status::failure("the result has no volume");
    const FluenceGrid& g = r.trace.volumes.front();
    double top = 0;
    for (std::size_t c = 0; c < g.cells(); ++c)
        top = std::max(top, g.energyDensity(c));
    for (const SpatialPartResult& pr : r.parts) {
        const SpatialPart& p = pr.part;
        if (p.kind == "plane") {
            double peak = 0;
            for (double v : pr.result.v)
                peak = std::max(peak, v);
            if (Status s = writeHeatmapPng((dir / (p.id + "-target.png")).string(), pr.target.raster(), 1.0); !s)
                return s;
            if (Status s = writeHeatmapPng((dir / (p.id + "-result.png")).string(), pr.result, peak); !s)
                return s;
        } else {
            // Across the part: the slice of constant z through it (constant x for a line along z).
            const Vec3 at = p.centre();
            const int k = std::clamp(int(std::floor((at.z() - g.lower.z()) / g.cell.z())), 0, g.nz - 1);
            if (Status s = writeHeatmapPng((dir / (p.id + "-slice-z.png")).string(), g.slice('z', k), top); !s)
                return s;
            if (p.kind == "line") {
                const int i = std::clamp(int(std::floor((at.x() - g.lower.x()) / g.cell.x())), 0, g.nx - 1);
                if (Status s = writeHeatmapPng((dir / (p.id + "-slice-x.png")).string(), g.slice('x', i), top); !s)
                    return s;
            }
        }
    }
    for (char axis : {'x', 'y', 'z'}) {
        const std::string name = std::string("projection-") + axis + ".png";
        if (Status s = writeHeatmapPng((dir / name).string(), g.projection(axis), top); !s)
            return s;
    }
    {
        // The energy density for volume rendering elsewhere (legacy VTK, structured points, x fastest).
        std::ofstream f(dir / "energy-density.vtk");
        f << "# vtk DataFile Version 3.0\nRESONANT energy density (J/m^3) of " << r.spec.base.id << "\nASCII\nDATASET STRUCTURED_POINTS\n";
        f << "DIMENSIONS " << g.nx << " " << g.ny << " " << g.nz << "\n";
        const Vec3 o = g.cellCentre(0, 0, 0);
        f << "ORIGIN " << o.x() << " " << o.y() << " " << o.z() << "\nSPACING " << g.cell.x() << " " << g.cell.y() << " " << g.cell.z() << "\n";
        f << "POINT_DATA " << g.cells() << "\nSCALARS energy_density float 1\nLOOKUP_TABLE default\n";
        for (std::size_t c = 0; c < g.cells(); ++c)
            f << float(g.energyDensity(c)) << ((c + 1) % 8 == 0 ? "\n" : " ");
        f << "\n";
        if (!f)
            return Status::failure("cannot write energy-density.vtk in " + folder);
    }
    {
        // The recorded ray paths as polylines.
        std::ofstream f(dir / "rays.obj");
        f << "# RESONANT ray paths (" << r.trace.paths.size() << " segments), metres\n";
        for (const PathSegment& s : r.trace.paths)
            f << "v " << s.from.x() << " " << s.from.y() << " " << s.from.z() << "\nv " << s.to.x() << " " << s.to.y() << " " << s.to.z() << "\n";
        for (std::size_t k = 0; k < r.trace.paths.size(); ++k)
            f << "l " << 2 * k + 1 << " " << 2 * k + 2 << "\n";
        if (!f)
            return Status::failure("cannot write rays.obj in " + folder);
    }
    std::ofstream f(dir / "report.json");
    f << r.report.dump(1) << "\n";
    return f ? Status::success() : Status::failure("cannot write report.json in " + folder);
}

}  // namespace resonant::optics
