#pragma once

// Architectural families (REQ-CHAT-20261128-097, RES-FAM-035..038, ADR-000243):
// reusable starting points for the internal geometry of a material - strut and
// sheet lattices, cellular solids, fibre composites - each with its own
// parameters, its own geometry and its own relations. A family is geometry:
// the fraction of the cell that is solid follows from its parameters, by a
// closed form where one exists and by sampling the cell otherwise. Families do
// not share one behaviour: each lists the scaling relations that apply to it,
// with their validity and source, and a relation is never borrowed from
// another family. User-defined geometry is not restricted to these.
//
//   cubic              struts along the cell edges                        exact closed form
//   octet-truss        struts between face-centred-cubic neighbours       first-order closed form
//   tetrahedral        struts with the four-fold connectivity of diamond   first-order closed form
//   gyroid, diamond, primitive   sheets about a triply periodic level set  first-order closed form
//   closed-cell-cubic  walls on the cell faces                             exact closed form
//   custom-implicit    solid where a sampled scalar field is below a level  counted
//
// No physics here: the relations are algebra on stated constituent values; the
// solvers and the derivations are in the domains and in coupling.

#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::matter {

struct FamilyParameter {
    std::string key, title, unit;
    double minimum = 0.0;  // exclusive
    std::string note;
};

// A relation between the relative density and a relative property of the cell:
// value = coefficient x density^exponent, in a stated direction.
struct ScalingLaw {
    std::string property;   // stiffness, conductivity
    std::string direction;  // "[100]", "isotropic", ...
    double coefficient = 0.0, exponent = 1.0;
    std::string expression;
    std::string validity;
    std::string source;
    double at(double relativeDensity) const;
    nlohmann::json toJson() const;
};

struct Family {
    std::string id, title;
    std::string category;   // lattice, cellular
    std::string topology;   // strut, sheet, closed-cell, implicit
    std::string behaviour;  // stretch-dominated, bending-dominated, direction-dependent, unstated
    std::vector<FamilyParameter> parameters;
    std::string closedForm;  // the closed form of the relative density, in words; empty: none
    bool exact = false;      // the closed form is exact (else first order in the slenderness)
    std::vector<ScalingLaw> laws;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

const std::vector<Family>& families();
const Family* findFamily(const std::string& id);

using FamilyParameters = std::map<std::string, double>;

// Every parameter of the family present, positive, and the walls or struts
// slender enough for the cell's description (refused otherwise, with the limit).
Status checkParameters(const Family& family, const FamilyParameters& parameters);

// Whether a point of the unit cell (fractional coordinates, any real numbers:
// the cell is periodic) lies in the solid. The parameters must have been checked.
bool insideSolid(const Family& family, const FamilyParameters& parameters, const std::array<double, 3>& fractional);

struct ClosedForm {
    double value = 0.0;
    bool exact = false;
    std::string expression, validity;
};
Result<ClosedForm> closedFormDensity(const Family& family, const FamilyParameters& parameters);

// The relative density counted on n^3 points of the cell - a low-discrepancy
// sequence, not a grid, so that struts and walls along the cell's axes are counted
// without a grid's bias - with the change from an eighth of the points as the
// estimate of its error.
struct DensityEstimate {
    double value = 0.0;
    int samples = 0;      // n: the count is n^3 points
    double change = 0.0;  // |value(n^3 points) - value(n^3 / 8 points)|
};
Result<DensityEstimate> sampledDensity(const Family& family, const FamilyParameters& parameters, int n = 48);

// The unit cell on a grid of n^3 voxels (x fastest): 1 solid, 0 empty. Several
// families give their union (a hybrid lattice).
struct FamilyInstance {
    std::string family;
    FamilyParameters parameters;
};
Result<std::vector<std::uint8_t>> voxelize(const std::vector<FamilyInstance>& instances, int n);

// The solid fraction of each voxel of the cell (x fastest), from sub^3 low-discrepancy points inside it: a
// voxel cut by a strut or a wall is partly solid. With these, a property of the cell changes
// continuously with a dimension instead of in steps of one voxel (REQ-CHAT-20261128-105).
Result<std::vector<double>> voxelSolidFractions(const std::vector<FamilyInstance>& instances, int n, int sub = 3);

// The cell as the specification of a multiscale voxel RVE (generator "voxels",
// periodic), with the names of its two phases. The cell size is that of the first
// instance.
Result<nlohmann::json> rveSpecification(const std::vector<FamilyInstance>& instances, int n, const std::string& solidPhase = "solid",
                                        const std::string& emptyPhase = "void");

// A custom implicit surface: solid where the sampled field (n^3 values, x fastest)
// is below the level. Returns the voxels; the relative density is their mean.
Result<std::vector<std::uint8_t>> voxelizeImplicit(const std::vector<double>& field, int n, double level);
double solidFraction(const std::vector<std::uint8_t>& voxels);

// The parameter value at which the family reaches a relative density (the other
// parameters as given), by bisection on the closed form where it is exact and on the
// counted density otherwise (to about one per cent).
Result<double> parameterForDensity(const Family& family, FamilyParameters parameters, const std::string& key, double relativeDensity);

// A graded lattice: one parameter varies from cell to cell along a direction
// (from + (to - from) s^exponent at the cell's centre s). The relative density of
// each cell, by the closed form where it is exact, else counted.
struct FamilyGrading {
    std::string parameter;
    double from = 0.0, to = 0.0, exponent = 1.0;
    int cells = 1;
};
Result<std::vector<double>> gradedDensity(const Family& family, const FamilyParameters& parameters, const FamilyGrading& grading);

// The family parameters of a feature (its dimensions cellSize, strutDiameter,
// wallThickness), and its relative density from its family: the closed form where
// it is exact, else the count on the cell. Refused when the feature names no
// family, an unknown one, or one its shape does not fit.
Result<FamilyParameters> familyParametersOf(const Feature& feature);
struct FamilyDensity {
    double value = 0.0;
    std::string method;  // "closed form (exact)" or "counted on the cell"
    double error = 0.0;  // the count's own change with eight times fewer points; 0 for the closed form
};
Result<FamilyDensity> familyDensityOf(const Feature& feature);

// How a family's members lie with respect to a direction (the build direction of a
// layer-wise process), for the manufacturability analysis (RES-FAM-049):
//   struts   each distinct strut direction with its inclination from the plane normal to
//            the direction (0: lying in a layer, pi/2: standing on it), its length in cell
//            sizes and how many struts of the cell have it
//   sheets   the share of the sheet's area inclined less than a limit from that plane
//            (sampled on the level set); closed cells: the walls lying in a layer
struct MemberInclination {
    std::array<double, 3> direction{0.0, 0.0, 0.0};  // a strut's unit direction
    double inclination = 0.0;                        // rad from the layer plane
    double length = 0.0;                             // in cell sizes
    int count = 0;
};
std::vector<MemberInclination> strutInclinations(const Family& family, const std::array<double, 3>& buildDirection);
// The share of a sheet or wall family's surface area inclined less than `limit`
// (rad) from the layer plane. Fails for families without sheets or walls.
Result<double> flatAreaShare(const Family& family, const FamilyParameters& parameters, const std::array<double, 3>& buildDirection, double limit);
// Whether the family's empty space is enclosed (closed cells): it cannot be emptied or reached.
bool enclosesVoids(const Family& family);

// --- composites (RES-FAM-037) -------------------------------------------------------------------

// A unidirectional lamina of aligned fibres in a matrix, both isotropic:
//   E1    rule of mixtures for continuous fibres; Halpin-Tsai with xi = 2 l/d for discontinuous ones
//   E2    Halpin-Tsai, xi = 2 (circular fibres)
//   G12   Halpin-Tsai, xi = 1
//   nu12  rule of mixtures
// The 1 axis is the fibre direction: the region's orientation and the layer's
// in-plane angle place it.
struct FibreComposite {
    double fibreModulus = 0.0, matrixModulus = 0.0;  // Pa
    double fibrePoisson = 0.0, matrixPoisson = 0.0;
    double fibreFraction = 0.0;                      // volume
    double aspectRatio = 0.0;                        // l/d of discontinuous fibres; 0: continuous
};
struct Lamina {
    double E1 = 0.0, E2 = 0.0, G12 = 0.0, nu12 = 0.0;
    std::string method, validity;
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};
Result<Lamina> unidirectionalLamina(const FibreComposite& composite);
// The lamina of a region whose composition holds the fibre and the matrix: their
// Young's moduli and Poisson's ratios from the library (a missing one is refused,
// never substituted) and the fibre's volume fraction from the composition.
Result<Lamina> laminaOfRegion(const FunctionalRegion& region, const std::string& fibreConstituent, double aspectRatio, const MaterialLibrary& library);
// The lamina as the in-plane orthotropic set of a region (provenance estimated, the method as its source).
AnisotropicSet elasticSetOf(const Lamina& lamina);
// The Halpin-Tsai estimate M / Mm for a reinforcement ratio Mf / Mm, a fraction and a shape factor xi.
double halpinTsai(double ratio, double fraction, double xi);

// --- declared functions (RES-FAM-038) -----------------------------------------------------------

// What measures a function: the physical quantity and the analyses' metrics that give it.
struct FunctionKind {
    std::string id, title;
    std::string quantity;              // what is measured, with its unit
    std::vector<std::string> metrics;  // "analysis.metric" keys that measure it; empty: no analysis here does
};
const std::vector<FunctionKind>& functionKinds();
const FunctionKind* findFunctionKind(const std::string& id);

// How a declared function is supported:
//   measurable   it states a target and an analysis here gives a metric for its kind
//   stated       it states a target, but no analysis here measures it
//   intent       it states no target, only a documented intent
//   label        neither: a label, from which no performance is inferred
struct FunctionSupport {
    std::string function, kind, status;
    std::vector<std::string> metrics;
    std::string message;
};
std::vector<FunctionSupport> functionSupport(const Architecture& architecture);

}  // namespace resonant::matter
