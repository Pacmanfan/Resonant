#pragma once

// Assemblies of unit cells (RES-META-016): a finite periodic structure of
// counted cells with defects (missing, modified or replaced cells), graded
// parameters and graded cell dimensions, and explicitly placed cells for
// structures that are not periodic; and materials assigned by level (cell,
// region, inclusion, layer, interface).
//
// A finite assembly is a physical structure with ends; the infinite periodic
// medium is an approximation in which only the cell matters. The two are
// kept apart: `periodicity` says which one a description stands for, and a
// Bloch analysis of a finite assembly says that it analyses the cell.
#include "metastructure/UnitCell.h"

namespace resonant::metastructure {

enum class DefectKind { Missing, Modified, Replaced };
std::string_view toString(DefectKind kind);

struct CellDefect {
    std::array<int, 3> index{0, 0, 0};
    DefectKind kind = DefectKind::Missing;
    std::map<std::string, double> parameters;  // Modified: cell parameter key -> value
    std::optional<UnitCell> replacement;       // Replaced: a cell with the same lattice
    std::string note;
};

enum class GradingProfile { Linear, Power, Table };
std::string_view toString(GradingProfile profile);

// A cell parameter that varies with the cell's index along one direction.
struct Grading {
    std::string parameter;      // a UnitCell parameter key
    int axis = 0;               // the translation along which it varies
    GradingProfile profile = GradingProfile::Linear;
    double start = 0.0, end = 0.0;  // values at the first and the last cell (or at the middle and the edge when symmetric)
    double exponent = 1.0;      // Power: start + (end - start) s^exponent
    std::vector<double> table;  // Table: one value per cell along the axis
    bool symmetric = false;     // the profile runs from the middle of the assembly to both ends

    // The value for cell `index` of `count`.
    double valueAt(int index, int count) const;
};

// A material given to part of an assembly (RES-META-017). Assignments are applied in order after the
// gradings and defects, so a later one wins over an earlier one and all win over the cell's own references.
//   level "cell"       the background (matrix) of the cells
//   level "region"     the region with id `target`
//   level "inclusion"  regions of role inclusion or resonator: the one with id `target`, or all when it is empty
//   level "layer"      regions of role layer: the one with id `target`, or all when it is empty
//   level "interface"  the interface with id `target`
struct MaterialAssignment {
    std::string level = "region";
    std::string target;
    std::optional<std::array<int, 3>> cell;  // only this cell; unset: every cell
    std::string materialId;
    std::string note;
};

enum class Periodicity {
    Finite,                // the structure that is there: `counts` cells, with ends
    InfiniteApproximation  // the cell repeated without end: valid far from the ends of a long structure
};
std::string_view toString(Periodicity periodicity);

struct PlacedCell {
    UnitCell cell;
    Vec3 origin = Vec3::Zero();  // m, the corner of its translations
};

struct RegionHit {
    bool inside = false;                 // the point lies in the assembly
    std::array<int, 3> index{0, 0, 0};   // which cell; -1 for a placed cell
    int placed = -1;                     // index into `placed`, or -1
    const UnitCell* cell = nullptr;      // the resolved cell (gradings and defects applied)
    const CellRegion* region = nullptr;  // nullptr: the cell's matrix
    // The material at the point: the region's, or the cell's matrix material.
    const std::string& materialId() const;
    std::string treatment() const { return region ? region->treatment : std::string("material"); }
};

struct Assembly;

// An assembly with every cell worked out once: what solvers and displays query.
class ResolvedAssembly {
public:
    RegionHit at(const Vec3& point) const;
    const UnitCell& cell(int i, int j = 0, int k = 0) const;
    Vec3 cellOrigin(int i, int j = 0, int k = 0) const;
    std::array<int, 3> counts() const { return counts_; }
    // Axis-aligned box around all cells, m.
    Vec3 boundsMin() const { return min_; }
    Vec3 boundsMax() const { return max_; }
    // Total length of the assembly along translation `axis`, m.
    double extent(int axis) const { return offsets_[static_cast<size_t>(axis)].back(); }
    const std::vector<PlacedCell>& placed() const { return placed_; }
    // Every distinct material id used.
    std::vector<std::string> materialIds() const;

private:
    friend struct Assembly;
    size_t flat(int i, int j, int k) const
    {
        return static_cast<size_t>(i) + static_cast<size_t>(counts_[0]) * (static_cast<size_t>(j) + static_cast<size_t>(counts_[1]) * static_cast<size_t>(k));
    }
    std::array<int, 3> counts_{1, 1, 1};
    int dimensions_ = 1;
    Vec3 origin_ = Vec3::Zero();
    std::array<Vec3, 3> directions_;             // unit vectors of the translations
    std::array<std::vector<double>, 3> offsets_; // cumulative lengths along each translation, counts + 1 entries
    Mat3 inverseDirections_ = Mat3::Identity();
    std::vector<UnitCell> cells_;
    std::vector<PlacedCell> placed_;
    Vec3 min_ = Vec3::Zero(), max_ = Vec3::Zero();
};

struct Assembly {
    std::string id;
    std::string name;
    UnitCell cell;
    std::array<int, 3> counts{1, 1, 1};  // cells along each translation; 1 along the unused ones
    Vec3 origin = Vec3::Zero();          // m, corner of cell (0, 0, 0)
    std::vector<CellDefect> defects;
    std::vector<Grading> gradings;
    std::vector<MaterialAssignment> assignments;  // materials by level, on top of the cell's own references
    std::vector<PlacedCell> placed;      // cells outside the periodic arrangement
    Periodicity periodicity = Periodicity::Finite;

    size_t cellCount() const;
    // Cell (i, j, k) with the gradings, then the defects, then the material assignments applied.
    Result<UnitCell> cellAt(int i, int j = 0, int k = 0) const;
    // Structure checks: the cell, counts, defects inside the assembly and naming real parameters, gradings
    // that keep the cells tiling, every resolved cell valid (with its index in the message).
    std::vector<CellIssue> validate() const;
    bool valid() const;
    Result<ResolvedAssembly> resolve() const;

    // Design parameters: the cell's keys, counts.1..3, and grading/<n>/start | end | exponent (n from 0).
    std::vector<std::string> parameterKeys() const;
    Result<double> parameter(std::string_view key) const;
    Status setParameter(std::string_view key, double value);

    nlohmann::json toJson() const;
    static Result<Assembly> fromJson(const nlohmann::json& value);
};

}  // namespace resonant::metastructure
