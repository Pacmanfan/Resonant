#pragma once

// A field on a geometry (REQ-CHAT-20261128-012, RES-VIS-005, ADR-000248): scalar, vector or
// second-order tensor values, real or complex, at the points or in the cells of a geometry,
// at one state, a series of instants or one frequency, with an optional validity mask.
//
// Components are stored as separate views, so a solver's layout - interleaved, one array per
// component, a member of an array of structures - is used as it is. A tensor keeps its rank,
// its symmetry and the order of its stored components ("xx yy zz xy yz zx" is not the same as
// "xx yy zz yz zx xy"), and a strain says whether its shear components are engineering
// strains (gamma = 2 epsilon). Nothing here reduces a tensor to a scalar: that is a named
// derivation (visualization/DerivedQuantities).

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataGeometry.h"
#include "visualization/DataMetadata.h"
#include "visualization/ValueBuffer.h"

#include <Eigen/Core>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant::visualization {

enum class Association { Point, Cell };
std::string_view toString(Association value);
std::optional<Association> associationFromString(std::string_view text);

struct ComponentLayout {
    int rank = 0;                     // 0 scalar, 1 vector (3 components), 2 tensor (6 symmetric or 9 full)
    std::vector<std::string> labels;  // one per stored component, in storage order
    bool symmetric = false;           // rank 2 stored as its 6 distinct components
    bool engineeringShear = false;    // rank 2: the off-diagonal components are stored doubled (engineering strain)

    static ComponentLayout scalar() { return {0, {"value"}, false, false}; }
    static ComponentLayout vector() { return {1, {"x", "y", "z"}, false, false}; }
    // A symmetric tensor whose stored components are named by `order` (six of xx yy zz xy yz zx,
    // or the same pairs reversed, in any order).
    static ComponentLayout symmetricTensor(std::vector<std::string> order, bool engineeringShear = false)
    {
        return {2, std::move(order), true, engineeringShear};
    }
    static ComponentLayout fullTensor() { return {2, {"xx", "xy", "xz", "yx", "yy", "yz", "zx", "zy", "zz"}, false, false}; }

    int components() const { return static_cast<int>(labels.size()); }
    // For rank 2: the matrix entry (row, column) of stored component c, from its label.
    std::pair<int, int> entryOf(int component) const;
    Status validate() const;
};

// Where a value is not valid (inside a source's near-field limit, on a conductor): the same
// for every frame.
struct Mask {
    ValueView values;  // one per tuple
    bool nonzeroIsValid = false;
    std::string reason;  // what an invalid tuple means
    bool valid(std::size_t tuple) const { return (values.real(tuple) != 0.0) == nonzeroIsValid; }
};

struct FieldFrame {
    double time = 0.0;  // s, for a series (the instant of this frame)
    std::vector<ValueView> components;
};

class FieldDataset {
public:
    std::string id, name;
    Metadata metadata;
    std::shared_ptr<const Geometry> geometry;
    Association association = Association::Point;
    ComponentLayout layout = ComponentLayout::scalar();
    bool complex = false;
    std::vector<FieldFrame> frames;
    std::optional<Mask> mask;
    // When the values are category indices (a material map, a region id): the name of each.
    std::vector<std::string> categories;

    // Points or cells, by association.
    std::size_t tupleCount() const;
    std::size_t frameCount() const { return frames.size(); }
    bool valid(std::size_t tuple) const { return !mask || mask->valid(tuple); }

    std::complex<double> value(std::size_t frame, std::size_t tuple, int component = 0) const
    {
        return frames[frame].components[static_cast<std::size_t>(component)].value(tuple);
    }
    double real(std::size_t frame, std::size_t tuple, int component = 0) const
    {
        return frames[frame].components[static_cast<std::size_t>(component)].real(tuple);
    }
    Eigen::Vector3cd vector(std::size_t frame, std::size_t tuple) const;
    // The full 3x3 tensor (symmetric storage expanded; engineering shear halved: the tensor strain).
    Eigen::Matrix3cd tensor(std::size_t frame, std::size_t tuple) const;
    // The number of values that are wrapped (not copied) in the frames.
    std::size_t wrappedViews() const;

    // Everything consistent: the metadata, the geometry, the layout, one view per component of
    // the right length and type in every frame, the time description against the frames, the
    // interpolation against the association and the cells, the mask and the categories.
    Status validate() const;
};

}  // namespace resonant::visualization
