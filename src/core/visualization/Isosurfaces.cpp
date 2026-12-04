#include "visualization/Isosurfaces.h"

#include "visualization/FieldSampling.h"

#include <Eigen/Dense>

#include <cmath>
#include <cstdio>
#include <map>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

constexpr int kCorner[8][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
// The Freudenthal split: the six paths from corner 0 to corner 6 along the axes.
constexpr int kTets[6][4] = {{0, 1, 2, 6}, {0, 1, 5, 6}, {0, 3, 2, 6}, {0, 3, 7, 6}, {0, 4, 5, 6}, {0, 4, 7, 6}};

Result<FieldDataset> resampled(const FieldDataset& d, std::size_t frame, std::shared_ptr<const Geometry> geometry, const std::string& what)
{
    const std::size_t n = geometry->pointCount();
    const int components = d.layout.components();
    std::vector<std::vector<std::complex<double>>> values(static_cast<std::size_t>(components), std::vector<std::complex<double>>(n));
    std::vector<std::uint8_t> valid(n, 1);
    bool anyInvalid = false;
    const double tolerance = 1e-6 * std::max(d.geometry->characteristicSpacing(), 1e-300);
    for (std::size_t i = 0; i < n; ++i) {
        auto s = sampleValidated(d, frame, geometry->position(i), tolerance);
        if (!s)
            return Result<FieldDataset>::failure(s.message());
        if (!s.value().valid) {
            valid[i] = 0;
            anyInvalid = true;
            continue;
        }
        for (int c = 0; c < components; ++c)
            values[static_cast<std::size_t>(c)][i] = s.value().values[static_cast<std::size_t>(c)];
    }
    FieldDataset out;
    out.id = d.id + "/" + what;
    out.name = what + " of " + (d.name.empty() ? d.metadata.quantity.name : d.name);
    out.geometry = std::move(geometry);
    out.layout = d.layout;
    out.complex = d.complex;
    out.categories = d.categories;
    out.metadata = d.metadata;
    out.metadata.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " dataset '" + d.name + "'");
    out.metadata.derivation.push_back(what + ": read at " + std::to_string(n) + " points by the data's " + std::string(toString(d.metadata.interpolation)) +
                                      " interpolation");
    out.metadata.provenance = Provenance::Derived;
    // A standard uncertainty stated for the values still applies to the values read; one stated per
    // source sample does not follow the samples to new points.
    std::size_t dropped = 0;
    std::erase_if(out.metadata.uncertainty, [&](const UncertaintyEntry& u) {
        const bool perSample = u.perSample.has_value();
        dropped += perSample;
        return perSample;
    });
    if (dropped > 0) {
        out.metadata.assumptions.push_back("the source's per-sample uncertainty is not carried to the points read");
        if (out.metadata.uncertainty.empty())
            out.metadata.declareUnknown("uncertainty", "the source states its uncertainty per source sample only");
    }
    const bool constant = d.association == Association::Cell || d.metadata.interpolation == Interpolation::Nearest ||
                          d.metadata.interpolation == Interpolation::CellConstant;
    out.metadata.interpolation = constant ? Interpolation::Nearest : Interpolation::Linear;
    out.metadata.spacing = out.geometry->characteristicSpacing();
    out.metadata.resolution = std::to_string(n) + " points";
    if (d.metadata.time.kind == TimeKind::Series) {
        out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "the frame at t = " + number(d.frames[frame].time) + " s"};
    }
    FieldFrame f;
    for (auto& column : values) {
        if (d.complex)
            f.components.push_back(ValueView::own(std::move(column)));
        else {
            std::vector<double> real(column.size());
            for (std::size_t i = 0; i < column.size(); ++i)
                real[i] = column[i].real();
            f.components.push_back(ValueView::own(std::move(real)));
        }
    }
    out.frames.push_back(std::move(f));
    if (anyInvalid)
        out.mask = Mask{ValueView::own(valid), true, "the source has no value there"};
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

}  // namespace

Status isosurfaceSource(const FieldDataset& d)
{
    if (!d.geometry)
        return Status::failure("the dataset has no geometry");
    if (d.layout.rank != 0 || d.complex)
        return Status::failure("an isosurface is a level set of a real scalar: derive one first (a magnitude, a component, a level)");
    if (d.geometry->kind != GeometryKind::Grid || d.geometry->grid.dimension() != 3)
        return Status::failure("isosurfaces are extracted on a three-dimensional grid (a plane has contour lines)");
    if (d.association == Association::Point && d.metadata.interpolation == Interpolation::Linear)
        return Status::success();
    // What the values are between the samples says why there is no level set to draw (a per-cell
    // statistic over time, such as a peak pressure or an exposure, is nearest-sample: the largest
    // value between two cells is not the interpolation of theirs).
    const bool cells = d.association == Association::Cell || d.metadata.interpolation == Interpolation::CellConstant;
    const std::string held = cells ? "values constant over each cell, whose level sets lie on the cell faces"
                             : d.metadata.interpolation == Interpolation::Nearest
                                 ? "nearest-sample values (each sample's value up to halfway to the next), whose level sets lie on the faces "
                                   "between the samples"
                             : d.metadata.interpolation == Interpolation::None ? "values known at the samples only, with nothing between them"
                                                                               : "values read by element shape functions, not linearly between samples";
    return Status::failure("an isosurface is the level set of values read linearly between point samples, and '" +
                           (d.name.empty() ? d.metadata.quantity.name : d.name) + "' holds " + held +
                           (d.association == Association::Point ? ": show it as a volume or with discrete colours" : ": show it with discrete colours"));
}

Result<IsosurfaceSet> isosurfaces(const FieldDataset& d, std::size_t frame, const std::vector<double>& levels)
{
    using R = Result<IsosurfaceSet>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (Status s = isosurfaceSource(d); !s)
        return R::failure(s.message());
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    if (levels.empty())
        return R::failure("no level");
    const StructuredGrid& g = d.geometry->grid;
    const int nu = g.nu, nv = g.nv, nw = g.nw;
    const auto value = [&](int i, int j, int k) { return d.real(frame, g.index(i, j, k)); };
    // World gradient from index-space differences: df/di = grad . a, ... with a = axisU / (nu - 1).
    Eigen::Matrix3d m;
    m.col(0) = g.axisU / (nu - 1);
    m.col(1) = g.axisV / (nv - 1);
    m.col(2) = g.axisW / (nw - 1);
    const Eigen::Matrix3d toWorld = m.transpose().inverse();
    const auto gradient = [&](int i, int j, int k) {
        const auto diff = [&](int a, int b, int c, int axis) {
            int lo[3] = {a, b, c}, hi[3] = {a, b, c};
            const int n[3] = {nu, nv, nw};
            lo[axis] = std::max(0, lo[axis] - 1);
            hi[axis] = std::min(n[axis] - 1, hi[axis] + 1);
            return (value(hi[0], hi[1], hi[2]) - value(lo[0], lo[1], lo[2])) / std::max(1, hi[axis] - lo[axis]);
        };
        return Vec3(toWorld * Vec3(diff(i, j, k, 0), diff(i, j, k, 1), diff(i, j, k, 2)));
    };
    IsosurfaceSet set;
    set.unit = d.metadata.quantity.unit;
    for (double level : levels) {
        if (!std::isfinite(level))
            return R::failure("a level must be finite");
        Isosurface s;
        s.level = level;
        std::map<std::pair<std::size_t, std::size_t>, std::uint32_t> edgeVertex;
        const auto vertexOn = [&](const std::array<int, 3>& a, const std::array<int, 3>& b) {
            const std::size_t ia = g.index(a[0], a[1], a[2]), ib = g.index(b[0], b[1], b[2]);
            const auto key = std::minmax(ia, ib);
            auto found = edgeVertex.find(key);
            if (found != edgeVertex.end())
                return found->second;
            const double va = value(a[0], a[1], a[2]), vb = value(b[0], b[1], b[2]);
            const double t = (level - va) / (vb - va);
            const Vec3 p = (1.0 - t) * g.point(a[0], a[1], a[2]) + t * g.point(b[0], b[1], b[2]);
            const Vec3 grad = (1.0 - t) * gradient(a[0], a[1], a[2]) + t * gradient(b[0], b[1], b[2]);
            s.positions.push_back(p);
            s.normals.push_back(grad.norm() > 0.0 ? Vec3(-grad.normalized()) : Vec3::Zero());
            const auto index = static_cast<std::uint32_t>(s.positions.size() - 1);
            edgeVertex.emplace(key, index);
            return index;
        };
        for (int k = 0; k + 1 < nw; ++k)
            for (int j = 0; j + 1 < nv; ++j)
                for (int i = 0; i + 1 < nu; ++i) {
                    std::array<std::array<int, 3>, 8> c;
                    bool valid = true;
                    for (int q = 0; q < 8; ++q) {
                        c[static_cast<std::size_t>(q)] = {i + kCorner[q][0], j + kCorner[q][1], k + kCorner[q][2]};
                        valid = valid && d.valid(g.index(c[static_cast<std::size_t>(q)][0], c[static_cast<std::size_t>(q)][1], c[static_cast<std::size_t>(q)][2]));
                    }
                    if (!valid) {
                        ++s.skippedCells;
                        continue;
                    }
                    for (const auto& tet : kTets) {
                        std::array<std::array<int, 3>, 4> p;
                        std::array<bool, 4> above{};
                        int count = 0;
                        for (int q = 0; q < 4; ++q) {
                            p[static_cast<std::size_t>(q)] = c[static_cast<std::size_t>(tet[q])];
                            above[static_cast<std::size_t>(q)] = value(p[static_cast<std::size_t>(q)][0], p[static_cast<std::size_t>(q)][1], p[static_cast<std::size_t>(q)][2]) >= level;
                            count += above[static_cast<std::size_t>(q)];
                        }
                        if (count == 0 || count == 4)
                            continue;
                        std::vector<int> up, down;
                        for (int q = 0; q < 4; ++q)
                            (above[static_cast<std::size_t>(q)] ? up : down).push_back(q);
                        Vec3 centreUp = Vec3::Zero(), centreDown = Vec3::Zero();
                        for (int q : up)
                            centreUp += g.point(p[static_cast<std::size_t>(q)][0], p[static_cast<std::size_t>(q)][1], p[static_cast<std::size_t>(q)][2]);
                        for (int q : down)
                            centreDown += g.point(p[static_cast<std::size_t>(q)][0], p[static_cast<std::size_t>(q)][1], p[static_cast<std::size_t>(q)][2]);
                        const Vec3 outward = centreDown / static_cast<double>(down.size()) - centreUp / static_cast<double>(up.size());
                        std::vector<std::uint32_t> polygon;
                        if (up.size() == 1 || down.size() == 1) {
                            const int lone = up.size() == 1 ? up[0] : down[0];
                            for (int q = 0; q < 4; ++q)
                                if (q != lone)
                                    polygon.push_back(vertexOn(p[static_cast<std::size_t>(lone)], p[static_cast<std::size_t>(q)]));
                        } else {
                            // Two above (a, b), two below (c, d): the quadrilateral a-c, a-d, b-d, b-c.
                            const auto& a = p[static_cast<std::size_t>(up[0])];
                            const auto& b = p[static_cast<std::size_t>(up[1])];
                            const auto& cc = p[static_cast<std::size_t>(down[0])];
                            const auto& dd = p[static_cast<std::size_t>(down[1])];
                            polygon = {vertexOn(a, cc), vertexOn(a, dd), vertexOn(b, dd), vertexOn(b, cc)};
                        }
                        for (std::size_t t = 1; t + 1 < polygon.size(); ++t) {
                            std::array<std::uint32_t, 3> tri{polygon[0], polygon[t], polygon[t + 1]};
                            const Vec3 e1 = s.positions[tri[1]] - s.positions[tri[0]], e2 = s.positions[tri[2]] - s.positions[tri[0]];
                            Vec3 n = e1.cross(e2);
                            const double area = 0.5 * n.norm();
                            if (!(area > 0.0))
                                continue;
                            if (n.dot(outward) < 0.0)
                                std::swap(tri[1], tri[2]);
                            s.triangles.push_back(tri);
                            s.area += area;
                        }
                    }
                }
        set.surfaces.push_back(std::move(s));
    }
    set.notes.push_back("marching tetrahedra (six per cell, the Freudenthal split): the exact level set of the piecewise-linear interpolant of the "
                        "samples; shading normals from the data's gradient; the geometry is not smoothed");
    std::size_t skipped = 0;
    for (const Isosurface& s : set.surfaces)
        skipped = std::max(skipped, s.skippedCells);
    if (skipped > 0)
        set.notes.push_back(std::to_string(skipped) + " cell(s) with a masked sample are left out (" + d.mask->reason + ")");
    return set;
}

Geometry surfaceGeometry(const Isosurface& s)
{
    CellMesh mesh;
    mesh.points = std::make_shared<const std::vector<Vec3>>(s.positions);
    for (const auto& t : s.triangles)
        mesh.addCell(CellType::Triangle, {t[0], t[1], t[2]});
    if (mesh.offsets.empty())
        mesh.offsets.push_back(0);
    return Geometry::ofMesh(std::move(mesh));
}

Result<FieldDataset> sampleOnSurface(const FieldDataset& d, std::size_t frame, const Isosurface& s)
{
    if (Status v = d.validate(); !v)
        return Result<FieldDataset>::failure(v.message());
    if (frame >= d.frames.size())
        return Result<FieldDataset>::failure("the dataset has no frame " + std::to_string(frame));
    auto r = resampled(d, frame, std::make_shared<const Geometry>(surfaceGeometry(s)), "on the isosurface at " + number(s.level));
    if (r)
        r.value().metadata.interpolation = Interpolation::Linear;
    return r;
}

Result<FieldDataset> crossSection(const FieldDataset& d, std::size_t frame, const StructuredGrid& plane)
{
    if (Status v = d.validate(); !v)
        return Result<FieldDataset>::failure(v.message());
    if (frame >= d.frames.size())
        return Result<FieldDataset>::failure("the dataset has no frame " + std::to_string(frame));
    if (Status v = plane.validate(); !v)
        return Result<FieldDataset>::failure(v.message());
    if (plane.dimension() != 2)
        return Result<FieldDataset>::failure("a cross-section is a planar grid");
    if (d.geometry->kind == GeometryKind::Axis || d.geometry->kind == GeometryKind::Points)
        return Result<FieldDataset>::failure("a cross-section needs a field defined between its samples");
    return resampled(d, frame, std::make_shared<const Geometry>(Geometry::ofGrid(plane)), "cross-section");
}

}  // namespace resonant::visualization
