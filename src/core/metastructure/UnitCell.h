#pragma once

// The unit cell of an engineered wave structure (RES-META-015): a lattice,
// a background (matrix) region and shaped regions inside it - inclusions,
// voids, channels, cavities, layers - each with a material reference;
// lumped resonators embedded at points; interfaces between regions; an
// orientation; and the symmetry the description actually has.
//
// The cell is a description: it holds material references (ids of the
// project's material library), never property values, and no physics. A wave
// domain resolves the references into its own properties and applies its own
// equations (ADR-000241).
#include "metastructure/WaveLattice.h"

#include <map>
#include <optional>

namespace resonant::metastructure {

enum class ShapeKind {
    Circle,     // 2D disc / 3D sphere / 1D segment of half-length `radius`
    Rectangle,  // box of half-sizes `halfSize`, turned by `rotation` about z
    Ellipse,    // semi-axes `halfSize`, turned by `rotation` about z
    Polygon,    // 2D, vertices relative to `centre`, counter-clockwise or clockwise
    Slab,       // a layer: fractional coordinate along translation `axis` between `from` and `to`
    Annulus     // 2D ring between `innerRadius` and `radius`, with an optional opening (a split ring / a neck)
};
std::string_view toString(ShapeKind kind);
Result<ShapeKind> shapeKindFromString(std::string_view text);

// What a region is for. The role does not change how a solver treats the
// region - only its material does - but it tells the reader and the display.
enum class RegionRole { Inclusion, Void, Channel, Cavity, Layer, Wall, Resonator };
std::string_view toString(RegionRole role);
Result<RegionRole> regionRoleFromString(std::string_view text);

struct Shape {
    ShapeKind kind = ShapeKind::Circle;
    Vec3 centre = Vec3::Zero();    // m, from the cell's origin (the corner of the translations)
    double radius = 0.0;           // m
    double innerRadius = 0.0;      // m, Annulus
    double openingAngle = 0.0;     // rad, Annulus: angular width of the gap; 0 = closed
    double openingDirection = 0.0; // rad, Annulus: where the gap points, from the x axis
    Vec3 halfSize = Vec3::Zero();  // m, Rectangle / Ellipse
    double rotation = 0.0;         // rad about z
    std::vector<Vec3> vertices;    // m, Polygon
    int axis = 0;                  // Slab: 0, 1 or 2
    double from = 0.0, to = 0.0;   // Slab: fractional interval in [0, 1]

    // Whether a point (m, relative to the cell's origin, already inside the cell) lies in the shape.
    // `lattice` gives the fractional coordinate of slabs and the periodic images of the others.
    bool contains(const Vec3& point, const Lattice& lattice) const;
    // Area (2D) or length (1D) or volume (3D) of the shape, exact; clipping by the cell is not considered.
    double measure(const Lattice& lattice) const;
    // The smallest dimension of the shape, m: what a manufacturing limit applies to.
    double smallestFeature(const Lattice& lattice) const;
};

struct CellRegion {
    std::string id;
    RegionRole role = RegionRole::Inclusion;
    Shape shape;
    std::string materialId;  // a material of the project's library; "" for a void filled by nothing (treated per domain)
    // What this region is to a wave solver when the material alone does not say:
    // "material" (use the material), "rigid" (no motion), "pressure-release" (no pressure).
    std::string treatment = "material";
};

// A lumped resonator attached at a point of the cell. Its parameters are the
// physical ones of its kind; a domain decides whether and how it couples it.
struct EmbeddedResonator {
    std::string id;
    std::string kind;   // "mass-spring", "helmholtz", "membrane", "side-branch"
    Vec3 position = Vec3::Zero();  // m, from the cell's origin
    std::map<std::string, double> parameters;  // SI: e.g. mass, stiffness, damping; cavityVolume, neckArea, neckLength
};

struct CellInterface {
    std::string id;
    std::string regionA, regionB;  // region ids; "" is the matrix
    // "continuous" (pressure and normal velocity continuous / bonded), "rigid", "impedance", "sliding", "spring".
    std::string condition = "continuous";
    std::map<std::string, double> parameters;  // e.g. impedance (Pa s/m), stiffness (N/m^3)
    std::string materialId;  // an interface-level material assignment (a coating, a film), or ""
};

struct CellIssue {
    std::string severity;  // "error" or "warning"
    std::string code;
    std::string message;
};

struct ManufacturingLimits {
    double minimumFeature = 0.0;  // m: smallest region dimension that can be made; 0 = none
    double minimumWall = 0.0;     // m: smallest gap between a region and the next one or its own periodic image; 0 = none
};

struct UnitCell {
    std::string id;
    std::string name;
    Lattice lattice;
    std::string matrixMaterialId;      // the background material
    std::vector<CellRegion> regions;   // later regions lie on top of earlier ones where they overlap
    std::vector<EmbeddedResonator> resonators;
    std::vector<CellInterface> interfaces;
    double orientation = 0.0;          // rad about z: the cell's content turned about the cell's centre; the lattice stays
    double thickness = 0.0;            // m: extent along the invariant direction of a 1D or 2D cell; 0 = per unit length
    ManufacturingLimits manufacturing;

    // The region at a point (m, relative to the cell's origin; any point: it is reduced into the cell first).
    // nullptr: the matrix.
    const CellRegion* regionAt(const Vec3& point) const;
    const CellRegion* region(std::string_view id) const;
    CellRegion* region(std::string_view id);
    const EmbeddedResonator* resonator(std::string_view id) const;

    // Fraction of the cell covered by a region (as it is seen: overlaps go to the later region), by sampling
    // `samplesPerAxis`^dimensions points; "" = the matrix. Exact for a single circle, rectangle or slab inside the cell.
    double fillFraction(std::string_view regionId, int samplesPerAxis = 0) const;
    // Fraction of the cell that is void (role Void, or no material and treatment "material").
    double voidFraction(int samplesPerAxis = 0) const;

    // Design parameters (RES-META-015): the editable numbers of the cell by key.
    //   lattice.a, lattice.b            lengths of the first two translations (the shape of the cell is kept)
    //   region/<id>/radius | innerRadius | openingAngle | rotation | width | height | from | to | x | y | z
    //   resonator/<id>/<parameter>
    //   interface/<id>/<parameter>
    //   orientation, thickness
    std::vector<std::string> parameterKeys() const;
    Result<double> parameter(std::string_view key) const;
    Status setParameter(std::string_view key, double value);
    // SI unit symbol of a parameter key ("m", "rad", "" ...); "" when unknown.
    std::string parameterUnit(std::string_view key) const;

    // Symmetry the description has (lattice and content together), found by comparing the region map with its
    // image on a grid: any of "mirror-x", "mirror-y", "inversion", "C3", "C4", "C6" (about the cell's centre).
    std::vector<std::string> symmetries(int samplesPerAxis = 48) const;

    // Structure checks: ids, shapes, regions inside or wrapping the cell, overlaps (a warning: the later
    // region wins), interfaces naming regions, resonators inside the cell, manufacturing limits.
    std::vector<CellIssue> validate() const;
    bool valid() const;

    nlohmann::json toJson() const;
    static Result<UnitCell> fromJson(const nlohmann::json& value);
};

// Common cells, for tests, examples and starting points.
UnitCell circularInclusionCell(const Lattice& lattice, double radius, std::string matrixMaterialId, std::string inclusionMaterialId);
UnitCell layeredCell(double thicknessA, double thicknessB, std::string materialA, std::string materialB);

}  // namespace resonant::metastructure
