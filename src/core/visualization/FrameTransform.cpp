#include "visualization/FrameTransform.h"

#include <cmath>
#include <cstdio>

namespace resonant::visualization {

namespace {

Vec3 apply(const RigidTransform& x, const Vec3& p) { return x.rotation * p + x.translation; }

std::string describe(const RigidTransform& x)
{
    char buffer[256];
    const Mat3& r = x.rotation;
    std::snprintf(buffer, sizeof buffer, "R = [%.6g %.6g %.6g; %.6g %.6g %.6g; %.6g %.6g %.6g], t = (%.6g, %.6g, %.6g) m", r(0, 0), r(0, 1),
                  r(0, 2), r(1, 0), r(1, 1), r(1, 2), r(2, 0), r(2, 1), r(2, 2), x.translation.x(), x.translation.y(), x.translation.z());
    return buffer;
}

ValueView storeLike(const ValueView& like, std::vector<std::complex<double>> values)
{
    const bool single = like.type() == ScalarType::Float32 || like.type() == ScalarType::ComplexFloat32;
    if (like.complex()) {
        if (single) {
            std::vector<std::complex<float>> out(values.size());
            for (std::size_t i = 0; i < values.size(); ++i)
                out[i] = {static_cast<float>(values[i].real()), static_cast<float>(values[i].imag())};
            return ValueView::own(std::move(out));
        }
        return ValueView::own(std::move(values));
    }
    if (single) {
        std::vector<float> out(values.size());
        for (std::size_t i = 0; i < values.size(); ++i)
            out[i] = static_cast<float>(values[i].real());
        return ValueView::own(std::move(out));
    }
    std::vector<double> out(values.size());
    for (std::size_t i = 0; i < values.size(); ++i)
        out[i] = values[i].real();
    return ValueView::own(std::move(out));
}

}  // namespace

Status RigidTransform::validate() const
{
    if (!rotation.allFinite() || !translation.allFinite())
        return Status::failure("the transform must be finite");
    if ((rotation.transpose() * rotation - Mat3::Identity()).cwiseAbs().maxCoeff() > 1e-9)
        return Status::failure("the rotation is not orthogonal (R^T R != I): a frame change does not stretch");
    if (rotation.determinant() < 0.0)
        return Status::failure("the rotation is a reflection (det R = -1): it would turn a right-handed frame into a left-handed one");
    return Status::success();
}

Result<Geometry> transformGeometry(const Geometry& g, const RigidTransform& x)
{
    if (Status s = x.validate(); !s)
        return Result<Geometry>::failure(s.message());
    Geometry out = g;
    const auto movePoints = [&](const std::shared_ptr<const std::vector<Vec3>>& points) {
        auto moved = std::make_shared<std::vector<Vec3>>();
        if (points) {
            moved->reserve(points->size());
            for (const Vec3& p : *points)
                moved->push_back(apply(x, p));
        }
        return std::shared_ptr<const std::vector<Vec3>>(std::move(moved));
    };
    switch (g.kind) {
    case GeometryKind::Points: out.points = movePoints(g.points); break;
    case GeometryKind::Mesh: out.mesh.points = movePoints(g.mesh.points); break;
    case GeometryKind::Grid:
        out.grid.origin = apply(x, g.grid.origin);
        out.grid.axisU = x.rotation * g.grid.axisU;
        out.grid.axisV = x.rotation * g.grid.axisV;
        out.grid.axisW = x.rotation * g.grid.axisW;
        break;
    case GeometryKind::Axis: break;  // not spatial
    }
    // Segments are pairs of points (a direction glyph runs from its anchor to anchor + direction,
    // so moving both ends turns the direction with the frame).
    for (Feature& f : out.features)
        for (auto& [a, b] : f.segments) {
            a = apply(x, a);
            b = apply(x, b);
        }
    return out;
}

Result<FieldDataset> transformDataset(const FieldDataset& s, const RigidTransform& x, const std::string& targetFrame)
{
    if (Status v = s.validate(); !v)
        return Result<FieldDataset>::failure("cannot transform an invalid dataset: " + v.message());
    if (targetFrame.empty())
        return Result<FieldDataset>::failure("name the frame the dataset is expressed in");
    if (s.geometry->kind == GeometryKind::Axis && s.layout.rank > 0)
        return Result<FieldDataset>::failure("a dataset on a non-spatial axis has no spatial frame to change");
    auto geometry = transformGeometry(*s.geometry, x);
    if (!geometry)
        return Result<FieldDataset>::failure(geometry.message());
    FieldDataset d = s;
    d.geometry = std::make_shared<const Geometry>(geometry.take());
    d.metadata.frame = targetFrame;
    d.metadata.derivation.push_back("expressed in the frame '" + targetFrame + "' from '" + s.metadata.frame + "': x' = R x + t, " + describe(x) +
                                    (s.layout.rank == 1 ? "; vectors v' = R v" : s.layout.rank == 2 ? "; tensors T' = R T R^T" : ""));
    if (s.layout.rank == 0)
        return d;  // scalars: the same values, no copy
    const std::size_t tuples = s.tupleCount();
    const int n = s.layout.components();
    for (std::size_t f = 0; f < s.frames.size(); ++f) {
        std::vector<std::vector<std::complex<double>>> values(static_cast<std::size_t>(n), std::vector<std::complex<double>>(tuples));
        for (std::size_t t = 0; t < tuples; ++t) {
            if (s.layout.rank == 1) {
                const Eigen::Vector3cd v = rotateVector(x.rotation, s.vector(f, t));
                for (int c = 0; c < 3; ++c)
                    values[static_cast<std::size_t>(c)][t] = v(c);
            } else {
                const Eigen::Matrix3cd m = rotateTensor(x.rotation, s.tensor(f, t));
                for (int c = 0; c < n; ++c) {
                    const auto [i, j] = s.layout.entryOf(c);
                    values[static_cast<std::size_t>(c)][t] = m(i, j) * ((s.layout.engineeringShear && i != j) ? 2.0 : 1.0);
                }
            }
        }
        for (int c = 0; c < n; ++c)
            d.frames[f].components[static_cast<std::size_t>(c)] =
                storeLike(s.frames[f].components[static_cast<std::size_t>(c)], std::move(values[static_cast<std::size_t>(c)]));
    }
    return d;
}

}  // namespace resonant::visualization
