#include "visualization/Glyphs.h"

#include "visualization/FieldSampling.h"
#include "visualization/Performance.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

struct Sample {
    Vec3 position;
    Vec3 vector;
};

Vec3 centroid(const Geometry& g, std::size_t cell)
{
    if (g.kind == GeometryKind::Grid) {
        const StructuredGrid& s = g.grid;
        const std::size_t cu = static_cast<std::size_t>(std::max(s.nu - 1, 1)), cv = static_cast<std::size_t>(std::max(s.nv - 1, 1));
        const auto iu = static_cast<int>(cell % cu), iv = static_cast<int>((cell / cu) % cv), iw = static_cast<int>(cell / (cu * cv));
        Vec3 c = Vec3::Zero();
        int n = 0;
        for (int du = 0; du <= (s.nu > 1); ++du)
            for (int dv = 0; dv <= (s.nv > 1); ++dv)
                for (int dw = 0; dw <= (s.nw > 1); ++dw) {
                    c += s.point(iu + du, iv + dv, iw + dw);
                    ++n;
                }
        return c / n;
    }
    const CellMesh& m = g.mesh;
    Vec3 c = Vec3::Zero();
    const int corners = m.types[cell] == CellType::Hexa20 ? 8 : m.nodesOf(cell);
    for (int k = 0; k < corners; ++k)
        c += (*m.points)[m.node(cell, k)];
    return c / corners;
}

}  // namespace

std::string_view toString(GlyphShape shape)
{
    switch (shape) {
    case GlyphShape::Arrow: return "arrow";
    case GlyphShape::Cone: return "cone";
    case GlyphShape::Line: return "line";
    case GlyphShape::Ribbon: return "ribbon";
    case GlyphShape::Axis: return "axis";
    }
    return "arrow";
}

std::optional<GlyphShape> glyphShapeFromString(std::string_view text)
{
    for (GlyphShape s : {GlyphShape::Arrow, GlyphShape::Cone, GlyphShape::Line, GlyphShape::Ribbon, GlyphShape::Axis})
        if (toString(s) == text)
            return s;
    return std::nullopt;
}

Result<GlyphSet> vectorGlyphs(const FieldDataset& d, std::size_t frame, const GlyphOptions& o)
{
    using R = Result<GlyphSet>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (d.layout.rank != 1)
        return R::failure("glyphs show a vector field ('" + d.metadata.quantity.name + "' is not one)");
    if (d.complex)
        return R::failure("harmonic phasors have no single direction: choose an instant first (the instantaneous value at a phase) or a part");
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    if (d.geometry->kind == GeometryKind::Axis)
        return R::failure("a dataset on a non-spatial axis has no positions for glyphs");
    if (o.stride < 1 || !(o.scale >= 0.0) || !(o.fixedLength >= 0.0) || !(o.width >= 0.0) || !(o.opacity >= 0.0 && o.opacity <= 1.0) ||
        !(o.minimumMagnitude >= 0.0))
        return R::failure("glyph options: a stride of at least 1, non-negative scale, length, width and minimum, an opacity of 0 to 1");
    const bool axisData = d.metadata.quantity.id.find("principal_direction") != std::string::npos;
    if (axisData && o.shape != GlyphShape::Axis)
        return R::failure("a principal direction is an axis, not an arrow (its sign is arbitrary): draw it with axis glyphs");
    if (o.color == GlyphColor::Dataset) {
        if (!o.colorDataset)
            return R::failure("colour by a dataset names the dataset");
        if (o.colorDataset->layout.rank != 0 || o.colorDataset->complex)
            return R::failure("the colour dataset must be a real scalar");
    }

    GlyphSet set;
    set.shape = o.shape;
    set.unit = d.metadata.quantity.unit;
    std::vector<Sample> samples;
    const Geometry& g = *d.geometry;
    if (o.resample) {
        if (Status s = o.resample->validate(); !s)
            return R::failure(s.message());
        const Geometry points = Geometry::ofGrid(*o.resample);
        for (std::size_t i = 0; i < points.pointCount(); ++i) {
            auto s = sampleAt(d, frame, points.position(i));
            if (!s)
                return R::failure(s.message());
            if (!s.value().valid) {
                ++set.leftOut;
                continue;
            }
            samples.push_back({points.position(i), Vec3(s.value().values[0].real(), s.value().values[1].real(), s.value().values[2].real())});
        }
        set.spacing = o.resample->maxSpacing();
        set.notes.push_back("resampled at " + std::to_string(points.pointCount()) + " grid points by the data's " +
                            std::string(toString(d.metadata.interpolation)) + " interpolation");
    } else {
        const std::size_t tuples = d.tupleCount();
        const auto take = [&](std::size_t t) {
            if (!d.valid(t)) {
                ++set.leftOut;
                return;
            }
            const Vec3 p = d.association == Association::Point ? g.position(t) : centroid(g, t);
            samples.push_back({p, d.vector(frame, t).real()});
        };
        if (g.kind == GeometryKind::Grid && d.association == Association::Point) {
            const StructuredGrid& s = g.grid;
            for (int iw = 0; iw < s.nw; iw += o.stride)
                for (int iv = 0; iv < s.nv; iv += o.stride)
                    for (int iu = 0; iu < s.nu; iu += o.stride)
                        take(s.index(iu, iv, iw));
            set.spacing = s.maxSpacing() * o.stride;
        } else {
            for (std::size_t t = 0; t < tuples; t += static_cast<std::size_t>(o.stride))
                take(t);
            set.spacing = g.characteristicSpacing() * o.stride;
            if (!(set.spacing > 0.0) && samples.size() > 1) {
                // A point set: the mean spacing of the points in their bounding box.
                Vec3 lo = samples.front().position, hi = lo;
                for (const Sample& s : samples) {
                    lo = lo.cwiseMin(s.position);
                    hi = hi.cwiseMax(s.position);
                }
                const double extent = (hi - lo).norm();
                set.spacing = extent / std::cbrt(static_cast<double>(samples.size()));
            }
        }
        if (o.stride > 1)
            set.notes.push_back("every " + std::to_string(o.stride) + " sample(s) along each axis");
    }
    if (!(set.spacing > 0.0))
        set.spacing = 1.0;

    double largest = 0.0;
    for (const Sample& s : samples)
        largest = std::max(largest, s.vector.norm());
    std::size_t zero = 0;
    const double reference = o.normalize ? largest : 1.0;
    double scale = 0.0;
    if (o.length == GlyphLength::Magnitude)
        scale = o.scale > 0.0 ? o.scale : (largest > 0.0 ? set.spacing / (largest / reference) : 0.0);
    const double fixed = o.fixedLength > 0.0 ? o.fixedLength : set.spacing;
    set.width = o.width > 0.0 ? o.width : 0.1 * set.spacing;
    for (const Sample& s : samples) {
        const double m = s.vector.norm();
        if (!(m > 0.0)) {
            ++zero;
            ++set.leftOut;
            continue;
        }
        if (m < o.minimumMagnitude) {
            ++set.leftOut;
            continue;
        }
        Glyph glyph;
        glyph.base = s.position;
        glyph.direction = s.vector / m;
        glyph.magnitude = m;
        glyph.length = o.length == GlyphLength::Magnitude ? (m / reference) * scale : fixed;
        switch (o.color) {
        case GlyphColor::Magnitude: glyph.colorValue = m; break;
        case GlyphColor::Constant: glyph.colorValue = 0.0; break;
        case GlyphColor::Dataset: {
            auto c = sampleAt(*o.colorDataset, std::min(frame, o.colorDataset->frames.size() - 1), s.position);
            if (!c || !c.value().valid) {
                ++set.leftOut;
                continue;
            }
            glyph.colorValue = c.value().values[0].real();
            break;
        }
        }
        set.glyphs.push_back(glyph);
    }
    set.largest = largest;
    set.opacity = o.opacity;
    set.scale = o.length == GlyphLength::Magnitude ? scale : 0.0;
    set.colorUnit = o.color == GlyphColor::Magnitude ? set.unit : o.color == GlyphColor::Dataset ? o.colorDataset->metadata.quantity.unit : "";
    const std::string unit = set.unit == "1" ? std::string() : " " + set.unit;
    if (o.length == GlyphLength::Magnitude && scale > 0.0) {
        if (o.normalize)
            set.notes.push_back("lengths normalized by the largest magnitude, " + number(largest) + unit + ": a glyph " + number(scale) +
                                " m long is that magnitude");
        else
            set.notes.push_back("length scale: a glyph 1 m long is " + number(1.0 / scale) + unit + " (" + number(0.01 / scale) + unit + " per cm)");
    } else if (o.length == GlyphLength::Fixed) {
        set.notes.push_back("direction only: every glyph is " + number(fixed) + " m long, whatever its magnitude");
    }
    if (o.shape == GlyphShape::Axis)
        set.notes.push_back("axes: drawn both ways from the point (the sign of the direction is arbitrary)");
    if (set.leftOut > 0)
        set.notes.push_back(std::to_string(set.leftOut) + " point(s) left out (masked, without a value, of zero magnitude" +
                            (o.minimumMagnitude > 0.0 ? ", or below " + number(o.minimumMagnitude) + unit : std::string()) + ")");
    if (zero > 0 && zero == samples.size())
        set.notes.push_back("the field is zero everywhere sampled");
    return set;
}

GlyphSet decimateGlyphs(const GlyphSet& glyphs, std::size_t budget)
{
    const Decimation d = decimate(glyphs.glyphs.size(), budget, "glyph");
    if (d.stride == 1)
        return glyphs;
    GlyphSet out = glyphs;
    out.glyphs.clear();
    out.glyphs.reserve(d.kept);
    for (std::size_t i = 0; i < glyphs.glyphs.size(); i += d.stride)
        out.glyphs.push_back(glyphs.glyphs[i]);
    out.leftOut += glyphs.glyphs.size() - out.glyphs.size();
    out.notes.push_back(d.notice);
    return out;
}

}  // namespace resonant::visualization
