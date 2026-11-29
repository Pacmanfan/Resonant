#include "visualization/FieldDataset.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace resonant::visualization {

std::string_view toString(Association value)
{
    return value == Association::Cell ? "cell" : "point";
}

std::optional<Association> associationFromString(std::string_view text)
{
    if (text == "point")
        return Association::Point;
    if (text == "cell")
        return Association::Cell;
    return std::nullopt;
}

// --- component layout --------------------------------------------------------------------------

std::pair<int, int> ComponentLayout::entryOf(int component) const
{
    const std::string& l = labels[static_cast<std::size_t>(component)];
    const auto axis = [](char c) { return c == 'x' ? 0 : c == 'y' ? 1 : c == 'z' ? 2 : -1; };
    if (l.size() != 2)
        return {-1, -1};
    return {axis(l[0]), axis(l[1])};
}

Status ComponentLayout::validate() const
{
    switch (rank) {
    case 0:
        if (labels.size() != 1)
            return Status::failure("a scalar has one component");
        break;
    case 1: {
        if (labels.size() != 3)
            return Status::failure("a vector has three components (x, y, z in the dataset's frame)");
        std::set<std::string> distinct(labels.begin(), labels.end());
        if (distinct.size() != 3)
            return Status::failure("a vector's component labels must differ");
        break;
    }
    case 2: {
        const std::size_t want = symmetric ? 6 : 9;
        if (labels.size() != want)
            return Status::failure(std::string("a ") + (symmetric ? "symmetric" : "full") + " tensor stores " + std::to_string(want) + " components");
        std::set<std::pair<int, int>> covered;
        for (int c = 0; c < components(); ++c) {
            auto [i, j] = entryOf(c);
            if (i < 0 || j < 0)
                return Status::failure("the tensor component label '" + labels[static_cast<std::size_t>(c)] + "' is not two of x, y, z");
            if (symmetric && i > j)
                std::swap(i, j);
            if (!covered.insert({i, j}).second)
                return Status::failure("the tensor component '" + labels[static_cast<std::size_t>(c)] + "' is stored twice");
        }
        if (engineeringShear && !symmetric)
            return Status::failure("engineering shear applies to a symmetric (strain) tensor");
        break;
    }
    default: return Status::failure("the rank must be 0 (scalar), 1 (vector) or 2 (second-order tensor)");
    }
    if (rank != 2 && (symmetric || engineeringShear))
        return Status::failure("symmetry and engineering shear describe a second-order tensor");
    return Status::success();
}

// --- dataset -----------------------------------------------------------------------------------

std::size_t FieldDataset::tupleCount() const
{
    if (!geometry)
        return 0;
    return association == Association::Point ? geometry->pointCount() : geometry->cellCount();
}

Eigen::Vector3cd FieldDataset::vector(std::size_t frame, std::size_t tuple) const
{
    return {value(frame, tuple, 0), value(frame, tuple, 1), value(frame, tuple, 2)};
}

Eigen::Matrix3cd FieldDataset::tensor(std::size_t frame, std::size_t tuple) const
{
    Eigen::Matrix3cd t = Eigen::Matrix3cd::Zero();
    for (int c = 0; c < layout.components(); ++c) {
        const auto [i, j] = layout.entryOf(c);
        std::complex<double> v = value(frame, tuple, c);
        if (layout.symmetric) {
            if (i != j && layout.engineeringShear)
                v *= 0.5;
            t(i, j) = v;
            t(j, i) = v;
        } else {
            t(i, j) = v;
        }
    }
    return t;
}

std::size_t FieldDataset::wrappedViews() const
{
    std::size_t n = 0;
    for (const FieldFrame& f : frames)
        for (const ValueView& v : f.components)
            n += v.copied() ? 0 : 1;
    return n;
}

Status FieldDataset::validate() const
{
    const std::string what = "'" + (name.empty() ? metadata.quantity.name : name) + "': ";
    const auto fail = [&](const std::string& m) { return Status::failure(what + m); };
    if (Status s = metadata.validate(); !s)
        return fail(s.message());
    if (!geometry)
        return fail("the dataset has no geometry");
    if (Status s = geometry->validate(); !s)
        return fail(s.message());
    if (Status s = layout.validate(); !s)
        return fail(s.message());
    const std::size_t tuples = tupleCount();
    if (association == Association::Cell && geometry->kind == GeometryKind::Points)
        return fail("a point set has no cells to hold values");

    // How values between samples may be read must fit where they are.
    const Interpolation in = metadata.interpolation;
    if (association == Association::Cell) {
        if (in != Interpolation::CellConstant && in != Interpolation::None)
            return fail("cell values are constant over their cell (cell-constant): interpolating them would smooth what the source "
                        "resolved only per cell");
    } else {
        if (in == Interpolation::CellConstant)
            return fail("point values are not cell-constant (use cell association for values per cell)");
        if (geometry->kind == GeometryKind::Points && in != Interpolation::None && in != Interpolation::Nearest)
            return fail("a point set has no connectivity to interpolate along");
        if (geometry->kind == GeometryKind::Mesh && in == Interpolation::Linear)
            for (CellType t : geometry->mesh.types)
                if (t == CellType::Hexa20)
                    return fail("values at the nodes of 20-node hexahedra follow the element's quadratic shape functions (element-shape), not "
                                "linear interpolation");
        if (geometry->kind != GeometryKind::Mesh && in == Interpolation::ElementShape)
            return fail("element shape functions need a mesh");
    }

    // Time against the frames.
    if (frames.empty())
        return fail("the dataset has no values");
    switch (metadata.time.kind) {
    case TimeKind::Static:
        if (frames.size() != 1)
            return fail("a static dataset has one frame (it has " + std::to_string(frames.size()) + ")");
        break;
    case TimeKind::Harmonic:
        if (frames.size() != 1)
            return fail("a harmonic dataset has one frame of phasors");
        if (!complex)
            return fail("a harmonic dataset holds complex phasors");
        break;
    case TimeKind::Series:
        for (std::size_t f = 0; f < frames.size(); ++f) {
            if (!std::isfinite(frames[f].time))
                return fail("frame " + std::to_string(f) + " has no finite time");
            if (f > 0 && !(frames[f].time > frames[f - 1].time))
                return fail("the frames' times must increase strictly");
        }
        break;
    }

    for (std::size_t f = 0; f < frames.size(); ++f) {
        const FieldFrame& frame = frames[f];
        if (frame.components.size() != static_cast<std::size_t>(layout.components()))
            return fail("frame " + std::to_string(f) + " has " + std::to_string(frame.components.size()) + " components, the layout " +
                        std::to_string(layout.components()));
        for (const ValueView& v : frame.components) {
            if (v.size() != tuples)
                return fail("frame " + std::to_string(f) + " has " + std::to_string(v.size()) + " values for " + std::to_string(tuples) + " " +
                            std::string(toString(association)) + "s");
            if (v.complex() != complex)
                return fail(complex ? "a complex dataset stores complex values" : "a real dataset stores real values");
        }
    }
    if (mask) {
        if (mask->values.size() != tuples)
            return fail("the mask has " + std::to_string(mask->values.size()) + " entries for " + std::to_string(tuples) + " tuples");
        if (mask->reason.empty())
            return fail("the mask must say what an invalid value means");
    }
    for (const UncertaintyEntry& u : metadata.uncertainty)
        if (u.perSample && u.perSample->size() != tuples)
            return fail("the per-sample uncertainty '" + u.description + "' has the wrong length");
    if (!categories.empty()) {
        if (layout.rank != 0 || complex)
            return fail("category indices are a real scalar");
        for (const FieldFrame& frame : frames)
            for (std::size_t t = 0; t < tuples; ++t) {
                const double v = frame.components[0].real(t);
                if (v < 0.0 || v >= static_cast<double>(categories.size()) || v != std::floor(v))
                    return fail("the value " + std::to_string(v) + " names no category");
            }
    }
    return Status::success();
}

}  // namespace resonant::visualization
