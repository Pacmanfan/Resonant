#include "metastructure/Dispersion.h"

#include <algorithm>
#include <cmath>

namespace resonant::metastructure {

namespace {
using json = nlohmann::json;

Vec3 toWavevector(const Lattice& l, const Vec3& reduced)
{
    const auto b = l.reciprocal();
    return reduced.x() * b[0] + reduced.y() * b[1] + reduced.z() * b[2];
}

ReciprocalNode node(std::string label, double r1, double r2 = 0.0, double r3 = 0.0)
{
    return {std::move(label), Vec3(r1, r2, r3)};
}

std::string pointLabel(const ReciprocalPath& path, size_t point)
{
    const size_t n = static_cast<size_t>(path.pointsPerSegment);
    if (point % n == 0)
        return path.nodes[point / n].label;
    const size_t s = path.segmentOf(point);
    return "between " + path.nodes[s].label + " and " + path.nodes[s + 1].label;
}

std::vector<BandGap> gapsIn(const BandStructure& bands, size_t from, size_t to, double minimumRelativeWidth)
{
    std::vector<BandGap> gaps;
    if (bands.bandCount() < 2 || to <= from)
        return gaps;
    for (size_t b = 0; b + 1 < bands.bandCount(); ++b) {
        BandGap g;
        g.lowerBand = static_cast<int>(b);
        g.lowerEdge = -1.0;
        g.upperEdge = std::numeric_limits<double>::infinity();
        for (size_t p = from; p < to; ++p) {
            if (bands.frequencies[b][p] > g.lowerEdge) {
                g.lowerEdge = bands.frequencies[b][p];
                g.lowerEdgePoint = p;
            }
            if (bands.frequencies[b + 1][p] < g.upperEdge) {
                g.upperEdge = bands.frequencies[b + 1][p];
                g.upperEdgePoint = p;
            }
        }
        if (g.upperEdge > g.lowerEdge && g.relativeWidth() >= minimumRelativeWidth) {
            g.lowerEdgeLabel = pointLabel(bands.path, g.lowerEdgePoint);
            g.upperEdgeLabel = pointLabel(bands.path, g.upperEdgePoint);
            gaps.push_back(g);
        }
    }
    return gaps;
}
}  // namespace

std::vector<Vec3> ReciprocalPath::wavevectors(const Lattice& lattice) const
{
    std::vector<Vec3> k;
    if (nodes.empty())
        return k;
    k.push_back(toWavevector(lattice, nodes[0].reduced));
    for (size_t s = 0; s + 1 < nodes.size(); ++s)
        for (int n = 1; n <= pointsPerSegment; ++n) {
            const double t = static_cast<double>(n) / pointsPerSegment;
            k.push_back(toWavevector(lattice, (1.0 - t) * nodes[s].reduced + t * nodes[s + 1].reduced));
        }
    return k;
}

std::vector<double> ReciprocalPath::distances(const Lattice& lattice) const
{
    const std::vector<Vec3> k = wavevectors(lattice);
    std::vector<double> d(k.size(), 0.0);
    for (size_t i = 1; i < k.size(); ++i)
        d[i] = d[i - 1] + (k[i] - k[i - 1]).norm();
    return d;
}

std::vector<size_t> ReciprocalPath::nodeIndices() const
{
    std::vector<size_t> idx;
    for (size_t s = 0; s < nodes.size(); ++s)
        idx.push_back(s * static_cast<size_t>(pointsPerSegment));
    return idx;
}

size_t ReciprocalPath::segmentOf(size_t point) const
{
    if (nodes.size() < 2)
        return 0;
    return std::min(point / static_cast<size_t>(pointsPerSegment), nodes.size() - 2);
}

Status ReciprocalPath::validate(const Lattice& lattice) const
{
    if (nodes.size() < 2)
        return Status::failure("a reciprocal path needs at least two nodes");
    if (pointsPerSegment < 1 || pointsPerSegment > 2000)
        return Status::failure("points per segment: 1 to 2000");
    for (size_t s = 0; s < nodes.size(); ++s) {
        for (int a = lattice.dimensions; a < 3; ++a)
            if (nodes[s].reduced[a] != 0.0)
                return Status::failure("node '" + nodes[s].label + "' has a component along a direction that is not a translation of the lattice");
        if (!nodes[s].reduced.allFinite())
            return Status::failure("node '" + nodes[s].label + "' is not finite");
        if (s > 0 && nodes[s].reduced.isApprox(nodes[s - 1].reduced, 1e-14) && (nodes[s].reduced - nodes[s - 1].reduced).norm() < 1e-14)
            return Status::failure("two consecutive nodes of the path coincide");
    }
    return Status::success();
}

json ReciprocalPath::toJson() const
{
    json ns = json::array();
    for (const ReciprocalNode& n : nodes)
        ns.push_back({{"label", n.label}, {"reduced", {n.reduced.x(), n.reduced.y(), n.reduced.z()}}});
    return {{"nodes", ns}, {"pointsPerSegment", pointsPerSegment}};
}

Result<ReciprocalPath> ReciprocalPath::fromJson(const json& value)
{
    using R = Result<ReciprocalPath>;
    if (!value.is_object() || !value.contains("nodes") || !value["nodes"].is_array())
        return R::failure("a reciprocal path is an object with nodes");
    ReciprocalPath p;
    p.pointsPerSegment = value.value("pointsPerSegment", 24);
    for (const json& n : value["nodes"]) {
        const json r = n.value("reduced", json::array());
        if (!r.is_array() || r.empty() || r.size() > 3)
            return R::failure("a path node needs its reduced coordinates (one to three numbers)");
        ReciprocalNode node;
        node.label = n.value("label", std::string());
        for (size_t i = 0; i < r.size(); ++i) {
            if (!r[i].is_number())
                return R::failure("a path node's coordinates are numbers");
            node.reduced[static_cast<Eigen::Index>(i)] = r[i].get<double>();
        }
        p.nodes.push_back(std::move(node));
    }
    return p;
}

ReciprocalPath highSymmetryPath(const Lattice& lattice, int pointsPerSegment)
{
    ReciprocalPath p;
    p.pointsPerSegment = pointsPerSegment;
    switch (lattice.kind) {
    case LatticeKind::Chain:
        p.nodes = {node("G", 0.0), node("X", 0.5)};
        break;
    case LatticeKind::Square:
        p.nodes = {node("G", 0.0), node("X", 0.5), node("M", 0.5, 0.5), node("G", 0.0)};
        break;
    case LatticeKind::Rectangular:
        p.nodes = {node("G", 0.0), node("X", 0.5), node("S", 0.5, 0.5), node("Y", 0.0, 0.5), node("G", 0.0)};
        break;
    case LatticeKind::Triangular:
    case LatticeKind::Hexagonal:
        p.nodes = {node("G", 0.0), node("M", 0.5), node("K", 2.0 / 3.0, 1.0 / 3.0), node("G", 0.0)};
        break;
    case LatticeKind::Cubic:
        p.nodes = {node("G", 0.0), node("X", 0.5), node("M", 0.5, 0.5), node("G", 0.0), node("R", 0.5, 0.5, 0.5), node("X", 0.5)};
        break;
    case LatticeKind::Custom:
        if (lattice.dimensions == 1)
            p.nodes = {node("G", 0.0), node("A", 0.5)};
        else
            p.nodes = {node("G", 0.0), node("A", 0.5), node("C", 0.5, 0.5), node("B", 0.0, 0.5), node("G", 0.0)};
        break;
    }
    return p;
}

bool pathBoundsIrreducibleZone(const Lattice& lattice, const ReciprocalPath& path)
{
    if (lattice.kind == LatticeKind::Custom)
        return false;
    const ReciprocalPath reference = highSymmetryPath(lattice, path.pointsPerSegment);
    if (reference.nodes.size() != path.nodes.size())
        return false;
    for (size_t i = 0; i < reference.nodes.size(); ++i)
        if ((reference.nodes[i].reduced - path.nodes[i].reduced).norm() > 1e-12)
            return false;
    return true;
}

json BandStructure::toJson() const
{
    return {{"lattice", lattice.toJson()}, {"path", path.toJson()}, {"distances", path.distances(lattice)}, {"frequencies", frequencies},
            {"method", method}, {"fidelity", fidelity}, {"convergence", convergence}, {"convergenceBasis", convergenceBasis},
            {"assumptions", assumptions}, {"warnings", warnings}};
}

json BandGap::toJson() const
{
    return {{"lowerBand", lowerBand}, {"lowerEdge", lowerEdge}, {"upperEdge", upperEdge}, {"width", width()}, {"centre", centre()},
            {"relativeWidth", relativeWidth()}, {"lowerEdgeAt", lowerEdgeLabel}, {"upperEdgeAt", upperEdgeLabel}, {"extent", extent},
            {"segment", segment}};
}

std::vector<BandGap> findBandGaps(const BandStructure& bands, double minimumRelativeWidth)
{
    std::vector<BandGap> gaps = gapsIn(bands, 0, bands.pointCount(), minimumRelativeWidth);
    for (BandGap& g : gaps)
        g.extent = "complete on the path";
    return gaps;
}

std::vector<BandGap> findDirectionalGaps(const BandStructure& bands, size_t segment, double minimumRelativeWidth)
{
    std::vector<BandGap> gaps;
    if (bands.path.nodes.size() < 2 || segment + 1 >= bands.path.nodes.size())
        return gaps;
    const size_t n = static_cast<size_t>(bands.path.pointsPerSegment);
    gaps = gapsIn(bands, segment * n, std::min(bands.pointCount(), (segment + 1) * n + 1), minimumRelativeWidth);
    for (BandGap& g : gaps) {
        g.extent = "directional";
        g.segment = bands.path.nodes[segment].label + "-" + bands.path.nodes[segment + 1].label;
    }
    return gaps;
}

std::vector<BandGap> partialGaps(const BandStructure& bands, double minimumRelativeWidth)
{
    const std::vector<BandGap> complete = findBandGaps(bands, minimumRelativeWidth);
    std::vector<BandGap> partial;
    for (size_t s = 0; s + 1 < bands.path.nodes.size(); ++s)
        for (const BandGap& g : findDirectionalGaps(bands, s, minimumRelativeWidth)) {
            const bool whole = std::any_of(complete.begin(), complete.end(), [&](const BandGap& c) { return c.lowerBand == g.lowerBand; });
            if (!whole)
                partial.push_back(g);
        }
    return partial;
}

std::vector<Vec3> zoneGrid(const Lattice& lattice, int n)
{
    std::vector<Vec3> k;
    const int n1 = n, n2 = lattice.dimensions > 1 ? n : 1, n3 = lattice.dimensions > 2 ? n : 1;
    for (int c = 0; c < n3; ++c)
        for (int b = 0; b < n2; ++b)
            for (int a = 0; a < n1; ++a)
                k.push_back(toWavevector(lattice, Vec3((a + 0.5) / n1 - 0.5, lattice.dimensions > 1 ? (b + 0.5) / n2 - 0.5 : 0.0,
                                                       lattice.dimensions > 2 ? (c + 0.5) / n3 - 0.5 : 0.0)));
    return k;
}

}  // namespace resonant::metastructure
