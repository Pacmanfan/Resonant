#pragma once

// Engineered wave structures in the full-wave solver (RES-META-018): an
// assembly of unit cells written into the grid's cell materials, and
// spatially varying property fields (density, bulk modulus or sound speed,
// attenuation) as a heterogeneous medium.
//
// The solver's equations already hold for a heterogeneous fluid
// (FdtdGrid.h): density and bulk modulus differ from cell to cell, and a
// face uses the mean density of its two cells, which keeps the pressure and
// the normal velocity continuous across an interface. Nothing is added to
// the equations here; a structure is geometry and material for them.
//
// Limits, stated in every report: the structure is stepped at the cell size
// (a region smaller than a few cells is not resolved, and the report says how
// many cells its smallest feature spans); a grid holds at most 255 materials,
// so a continuous field is represented by levels, with the largest deviation
// reported; solids are fluids with their density and longitudinal speed (no
// shear waves); interface conditions other than continuity are not placed in the grid and
// are listed as not represented; embedded lumped resonators are coupled to
// the grid by structureResonators (a separate step, listed until it is taken).
#include "acoustics/StructureMaterials.h"
#include "fdtd/FdtdGrid.h"
#include "metastructure/CellAssembly.h"

#include <functional>
#include <map>

namespace resonant::fdtd {

struct StructureGridReport {
    size_t structureCells = 0;        // grid cells inside the structure
    size_t rigidCells = 0, pressureReleaseCells = 0;
    std::map<std::string, size_t> cellsByMaterial;  // material reference -> grid cells
    double smallestFeatureCells = 0.0;  // the smallest region dimension, in grid cells (0: no regions)
    std::string smallestFeatureRegion;
    std::vector<std::string> notRepresented;  // what the description holds and the grid does not
    std::vector<std::string> warnings;
    nlohmann::json toJson() const;
};

// Writes `structure` into `grid` (its materials and its cell material indices). `gridOrigin` is the world
// position of the corner of grid cell (0, 0, 0); the grid's plane is the structure's x-y plane, and a cell
// takes the material at its centre. Cells outside the structure are left as they are. A one-dimensional
// structure fills the grid across its other directions. Fails when a material is missing from `materials`
// or the grid would need more than 255 materials.
Result<StructureGridReport> rasterizeStructure(const metastructure::ResolvedAssembly& structure, const acoustics::StructureMaterials& materials,
                                               const Vec3& gridOrigin, GridSpec& grid);

// The lumped resonators of a structure's cells as resonators of the grid (FdtdGrid.h GridResonator), each
// attached to the grid cell that holds its position, with the fluid of that cell:
//   helmholtz    M = rho l / S (l: the neck's effective length, end corrections included by the caller),
//                C = V / (rho c^2)
//   mass-spring,
//   membrane     a piston of area S: M = m / S^2, C = S^2 / k, and R = d / S^2 for a damping d (N s/m)
//   side-branch  refused: a tube is not a lumped element; build it as geometry (a channel region)
// A parameter "lossFactor" eta adds R = eta sqrt(M / C). In a two-dimensional grid the values are per metre
// along the invariant direction: the cell's `thickness` is the spacing of the resonators along it and is
// required. Call after the structure has been written into the grid (the host cell must be fluid).
Result<std::vector<GridResonator>> structureResonators(const metastructure::ResolvedAssembly& structure, const acoustics::StructureMaterials& materials,
                                                       const Vec3& gridOrigin, const GridSpec& grid);

// A heterogeneous medium given as fields over the grid's cells.
struct MediumSample {
    double density = 1.2;      // kg/m^3
    double soundSpeed = 343.0; // m/s
    double attenuation = 0.0;  // Np/m
    double bulkModulus() const { return density * soundSpeed * soundSpeed; }
    double impedance() const { return density * soundSpeed; }
};

struct MediumFieldReport {
    size_t levels = 0;                 // materials used
    bool exact = true;                 // every cell has exactly its own values
    double maxDensityError = 0.0;      // largest relative deviation of a cell's density from its field value
    double maxSoundSpeedError = 0.0;
    double maxAttenuationError = 0.0;  // absolute, Np/m
};

// Sets the grid's cells inside the index box [i0, i1) x [j0, j1) x [k0, k1) from `field`, evaluated at each
// cell's centre (world position, with `gridOrigin` as above). Up to `maxLevels` materials are added to the
// grid; when the field has more distinct values, cells are grouped by sound speed and each group takes the
// mean density and the mean compressibility of its cells (the averages that keep mass and compliance).
Result<MediumFieldReport> applyMediumField(GridSpec& grid, const Vec3& gridOrigin, const std::function<MediumSample(const Vec3&)>& field,
                                           std::array<int, 3> from, std::array<int, 3> to, int maxLevels = 200);

}  // namespace resonant::fdtd
